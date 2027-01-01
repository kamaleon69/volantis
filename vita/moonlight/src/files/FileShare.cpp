/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "files/FileShare.hpp"

#include <curl/curl.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>

#include "debug.hpp"

#ifndef VOLANTIS_FILES_PORT
#define VOLANTIS_FILES_PORT 48020
#endif

namespace
{

constexpr std::size_t MAX_LIST = 64 * 1024;

using File = std::unique_ptr<FILE, int (*)(FILE*)>;
File openFile(const std::string& path, const char* mode) { return File(std::fopen(path.c_str(), mode), std::fclose); }

std::string readAll(const std::string& path)
{
    std::string out;
    File file = openFile(path, "rb");
    if (!file)
        return out;
    char chunk[1024];
    for (std::size_t got; out.size() < 16 * 1024 && (got = std::fread(chunk, 1, sizeof(chunk), file.get())) > 0;)
        out.append(chunk, got);
    return out;
}

std::string base64(const std::string& data)
{
    std::string out((data.size() + 2) / 3 * 4 + 1, '\0');
    const int length = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&out[0]),
        reinterpret_cast<const unsigned char*>(data.data()), static_cast<int>(data.size()));
    out.resize(static_cast<std::size_t>(length));
    return out;
}

// RSA with SHA-256 over `message`, with the key the console paired with.
std::string sign(const std::string& keyPath, const std::string& message)
{
    const std::string pem = readAll(keyPath);
    std::unique_ptr<BIO, int (*)(BIO*)> in(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
    std::unique_ptr<EVP_PKEY, void (*)(EVP_PKEY*)> key(in ? PEM_read_bio_PrivateKey(in.get(), nullptr, nullptr, nullptr) : nullptr, EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX, void (*)(EVP_MD_CTX*)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    std::size_t length = 0;
    if (!key || !context || EVP_DigestSignInit(context.get(), nullptr, EVP_sha256(), nullptr, key.get()) != 1
        || EVP_DigestSignUpdate(context.get(), message.data(), message.size()) != 1
        || EVP_DigestSignFinal(context.get(), nullptr, &length) != 1)
        return "";
    std::string signature(length, '\0');
    if (EVP_DigestSignFinal(context.get(), reinterpret_cast<unsigned char*>(&signature[0]), &length) != 1)
        return "";
    signature.resize(length);
    return signature;
}

struct Sink
{
    std::string* text = nullptr;
    FILE* file        = nullptr;
    EVP_MD_CTX* hash  = nullptr;
    std::uint64_t got = 0, expected = 0;
    const std::function<void(int)>* progress = nullptr;
    int percent                              = -1;
};

std::size_t receive(char* data, std::size_t size, std::size_t count, void* user)
{
    Sink& sink             = *static_cast<Sink*>(user);
    const std::size_t part = size * count;
    if (sink.text)
    {
        if (sink.text->size() + part > MAX_LIST)
            return 0;
        sink.text->append(data, part);
        return part;
    }
    sink.got += part;
    if (sink.got > sink.expected || std::fwrite(data, 1, part, sink.file) != part)
        return 0;
    EVP_DigestUpdate(sink.hash, data, part);
    const int percent = static_cast<int>(sink.got * 100 / sink.expected);
    if (percent != sink.percent)
    {
        sink.percent = percent;
        (*sink.progress)(percent);
    }
    return part;
}

// HTTP status, or 0 if the PC did not answer.
long get(const std::string& url, curl_slist* headers, Sink& sink)
{
    CURL* curl = curl_easy_init();
    if (!curl)
        return 0;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
    // No total limit, a large file takes a while: give up when nothing arrives.
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 15L);
#if defined(__PSV__)
    curl_easy_setopt(curl, CURLOPT_PROXY, ""); // The PC is next door
#else
    curl_easy_setopt(curl, CURLOPT_NOPROXY, "*");
#endif
    long status         = 0;
    const CURLcode code = curl_easy_perform(curl);
    if (code == CURLE_OK)
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    else
        vita_log::warning("[Files] %s", curl_easy_strerror(code));
    curl_easy_cleanup(curl);
    return status;
}

files::Result signedGet(const std::string& address, const std::string& keyDir, const std::string& path, Sink& sink)
{
    const std::string base = "http://" + address + ":" + std::to_string(VOLANTIS_FILES_PORT);
    std::string nonce;
    Sink greeting;
    greeting.text = &nonce;
    if (get(base + "/hola", nullptr, greeting) != 200 || nonce.empty() || nonce.size() > 64
        || nonce.find_first_not_of("0123456789abcdef") != std::string::npos)
        return files::Result::Unreachable;

    const std::string certificate = readAll(keyDir + "/client.pem");
    const std::string signature   = sign(keyDir + "/key.pem", nonce + " GET " + path);
    if (certificate.empty() || signature.empty())
    {
        vita_log::error("[Files] No certificate to sign with in %s", keyDir.c_str());
        return files::Result::Failed;
    }
    curl_slist* headers = nullptr;
    for (const std::string& line : { "X-Volantis-Nonce: " + nonce, std::string("X-Volantis-Nombre: PS Vita"),
             "X-Volantis-Cert: " + base64(certificate), "X-Volantis-Firma: " + base64(signature) })
        headers = curl_slist_append(headers, line.c_str());
    const long status = get(base + path, headers, sink);
    curl_slist_free_all(headers);
    return status == 200 ? files::Result::Ok
        : status == 403  ? files::Result::Pending
        : status == 0    ? files::Result::Unreachable
        : status == 404  ? files::Result::Missing
                         : files::Result::Failed;
}

bool exists(const std::string& path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

// Never over a file that is already there: «game.vpk», «game (2).vpk»...
std::string freeName(const std::string& folder, const std::string& name)
{
    const std::size_t dot   = name.rfind('.');
    const std::string stem  = dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
    const std::string ending = name.substr(stem.size());
    std::string path        = folder + "/" + name;
    for (int i = 2; exists(path) && i < 100; ++i)
        path = folder + "/" + stem + " (" + std::to_string(i) + ")" + ending;
    return path;
}

void makeFolders(const std::string& folder)
{
    for (std::size_t slash = folder.find('/', 1); slash != std::string::npos; slash = folder.find('/', slash + 1))
        mkdir(folder.substr(0, slash).c_str(), 0777);
    mkdir(folder.c_str(), 0777);
}

}

namespace files
{

std::string safeName(const std::string& name)
{
    std::string out;
    for (const char c : name)
    {
        const unsigned char u = static_cast<unsigned char>(c);
        out += u < 32 || u == 127 || std::string("<>:\"/\\|?*").find(c) != std::string::npos ? '_' : c;
    }
    if (out.size() > 120)
        out = out.substr(out.size() - 120);
    // A cut in the middle of an accented letter would leave half of it.
    while (!out.empty() && (static_cast<unsigned char>(out[0]) & 0xC0) == 0x80)
        out.erase(0, 1);
    if (!out.empty() && out[0] == '.')
        out[0] = '_';
    return out.empty() ? "file" : out;
}

std::vector<Entry> parseList(const std::string& body)
{
    std::vector<Entry> out;
    std::stringstream lines(body);
    for (std::string line; out.size() < 200 && std::getline(lines, line);)
    {
        std::stringstream in(line);
        Entry entry;
        std::string size, left;
        if (!std::getline(in, entry.id, '\t') || !std::getline(in, size, '\t') || !std::getline(in, left, '\t')
            || !std::getline(in, entry.sha256, '\t') || !std::getline(in, entry.name))
            continue;
        entry.size = std::strtoull(size.c_str(), nullptr, 10);
        entry.left = static_cast<std::uint32_t>(std::strtoul(left.c_str(), nullptr, 10));
        if (entry.id.empty() || entry.id.size() > 32 || entry.id.find_first_not_of("0123456789abcdef") != std::string::npos
            || entry.sha256.size() != 64 || entry.size == 0)
            continue;
        entry.name = safeName(entry.name);
        out.push_back(entry);
    }
    return out;
}

Result fetchText(const std::string& address, const std::string& keyDir, const std::string& path, std::string& body)
{
    body.clear();
    Sink sink;
    sink.text = &body;
    return signedGet(address, keyDir, path, sink);
}

Result list(const std::string& address, const std::string& keyDir, std::vector<Entry>& entries)
{
    std::string body;
    const Result result = fetchText(address, keyDir, "/archivos", body);
    if (result == Result::Ok)
        entries = parseList(body);
    return result;
}

Result download(const std::string& address, const std::string& keyDir, const Entry& entry, const std::string& folder,
    const std::function<void(int)>& progress, std::string& saved)
{
    makeFolders(folder);
    const std::string part = folder + "/" + entry.id + ".part";
    std::unique_ptr<EVP_MD_CTX, void (*)(EVP_MD_CTX*)> hash(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    File file = openFile(part, "wb");
    if (!file || !hash || EVP_DigestInit_ex(hash.get(), EVP_sha256(), nullptr) != 1)
        return Result::Failed;

    Sink sink;
    sink.file     = file.get();
    sink.hash     = hash.get();
    sink.expected = entry.size;
    sink.progress = &progress;
    Result result = signedGet(address, keyDir, "/archivo/" + entry.id, sink);

    // Writes are only good once the file has been closed without errors.
    if (std::fclose(file.release()) != 0 && result == Result::Ok)
        result = Result::Failed;
    if (result == Result::Ok)
    {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int length = 0;
        EVP_DigestFinal_ex(hash.get(), digest, &length);
        std::string hex;
        for (unsigned int i = 0; i < length; ++i)
        {
            char two[3];
            std::snprintf(two, sizeof(two), "%02x", digest[i]);
            hex += two;
        }
        saved = freeName(folder, safeName(entry.name));
        if (sink.got != entry.size || hex != entry.sha256 || std::rename(part.c_str(), saved.c_str()) != 0)
            result = Result::Failed;
    }
    if (result != Result::Ok)
        std::remove(part.c_str());
    return result;
}

}
