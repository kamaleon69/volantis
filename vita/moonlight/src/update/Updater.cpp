/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "update/Updater.hpp"

#include <curl/curl.h>
#include <openssl/evp.h>
#include <sys/stat.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <sstream>
#include <vector>

#include "debug.hpp"

#if defined(__PSV__)
#include <psp2/appmgr.h>
#include <psp2/kernel/processmgr.h>
#endif

#ifndef VOLANTIS_UPDATE_URL
#define VOLANTIS_UPDATE_URL "https://github.com/kamaleon69/volantis/releases"
#endif
#ifndef VOLANTIS_DATA
#define VOLANTIS_DATA "ux0:data/volantis"
#endif
#ifndef VOLANTIS_APP
#define VOLANTIS_APP "ux0:app/VLNT00001"
#endif
#ifndef VOLANTIS_CA
#define VOLANTIS_CA "app0:resources/cacert.pem"
#endif

namespace
{

constexpr uint64_t MAX_PACKAGE = 200ull * 1024 * 1024;
constexpr std::size_t CHUNK    = 64 * 1024;
constexpr int MAX_ATTEMPTS     = 3;
const std::string STAGING      = VOLANTIS_DATA "/update";
const std::string PACKAGE      = VOLANTIS_DATA "/update.vpk";

using File = std::unique_ptr<FILE, int (*)(FILE*)>;
File openFile(const std::string& path, const char* mode) { return File(std::fopen(path.c_str(), mode), std::fclose); }

// Writes are only good once the file has been closed without errors.
bool closeWritten(File& file)
{
    FILE* raw = file.release();
    return raw && std::fclose(raw) == 0;
}

std::vector<int> numbers(const std::string& version)
{
    std::vector<int> out;
    std::stringstream in(version);
    for (std::string part; std::getline(in, part, '.');)
    {
        if (part.empty() || part.size() > 4 || part.find_first_not_of("0123456789") != std::string::npos)
            return {};
        out.push_back(std::atoi(part.c_str()));
    }
    return out.size() == 3 && version.back() != '.' ? out : std::vector<int> {};
}

bool safePath(const std::string& path)
{
    if (path.empty() || path.size() > 200 || path[0] == '/' || path.find_first_of(":\\\r\n") != std::string::npos)
        return false;
    std::stringstream in(path);
    for (std::string part; std::getline(in, part, '/');)
        if (part.empty() || part == "." || part == "..")
            return false;
    return true;
}

void makeParents(const std::string& root, const std::string& path)
{
    mkdir(root.c_str(), 0777);
    for (std::size_t at = path.find('/'); at != std::string::npos; at = path.find('/', at + 1))
        mkdir((root + "/" + path.substr(0, at)).c_str(), 0777);
}

std::vector<std::string> readList(const std::string& folder)
{
    std::vector<std::string> files;
    File list = openFile(folder + "/ready.txt", "rb");
    char line[512];
    while (list && std::fgets(line, sizeof(line), list.get()))
    {
        std::string path = line;
        path.erase(path.find_last_not_of("\r\n") + 1);
        if (!safePath(path))
            return {};
        files.push_back(path);
    }
    return files;
}

// Only the files it wrote itself are deleted; empty folders do no harm.
void discard(const std::string& folder)
{
    for (const auto& path : readList(folder))
        std::remove((folder + "/" + path).c_str());
    std::remove((folder + "/ready.txt").c_str());
    std::remove((folder + "/attempts.txt").c_str());
}

bool copyFile(const std::string& from, const std::string& to)
{
    File in = openFile(from, "rb"), out = openFile(to, "wb");
    if (!in || !out)
        return false;
    std::vector<unsigned char> buffer(CHUNK);
    std::size_t got;
    while ((got = std::fread(buffer.data(), 1, buffer.size(), in.get())) > 0)
        if (std::fwrite(buffer.data(), 1, got, out.get()) != got)
            return false;
    return !std::ferror(in.get()) && closeWritten(out);
}

uint32_t le(const unsigned char* p, int bytes)
{
    uint32_t v = 0;
    for (int i = 0; i < bytes; ++i)
        v |= static_cast<uint32_t>(p[i]) << (8 * i);
    return v;
}

struct Entry
{
    std::string path;
    uint32_t method, crc, packed, size, offset;
};

bool readEntries(FILE* zip, std::vector<Entry>& entries)
{
    if (std::fseek(zip, 0, SEEK_END) != 0)
        return false;
    const long total = std::ftell(zip);
    const long tail  = std::min<long>(total, 22 + 65535);
    if (tail < 22)
        return false;
    std::vector<unsigned char> end(tail);
    std::fseek(zip, total - tail, SEEK_SET);
    if (std::fread(end.data(), 1, end.size(), zip) != end.size())
        return false;
    long at = tail - 22;
    while (at >= 0 && le(&end[at], 4) != 0x06054b50)
        --at;
    if (at < 0)
        return false;
    const uint32_t count = le(&end[at + 10], 2), size = le(&end[at + 12], 4), start = le(&end[at + 16], 4);
    if (count == 0 || count > 5000 || static_cast<uint64_t>(start) + size > static_cast<uint64_t>(total))
        return false;
    std::vector<unsigned char> dir(size);
    std::fseek(zip, start, SEEK_SET);
    if (std::fread(dir.data(), 1, size, zip) != size)
        return false;
    std::size_t p = 0;
    for (uint32_t i = 0; i < count; ++i)
    {
        if (p + 46 > size || le(&dir[p], 4) != 0x02014b50)
            return false;
        const uint32_t name = le(&dir[p + 28], 2), extra = le(&dir[p + 30], 2), comment = le(&dir[p + 32], 2);
        if (p + 46 + name > size)
            return false;
        Entry e { std::string(reinterpret_cast<char*>(&dir[p + 46]), name), le(&dir[p + 10], 2), le(&dir[p + 16], 4), le(&dir[p + 20], 4), le(&dir[p + 24], 4), le(&dir[p + 42], 4) };
        p += 46 + name + extra + comment;
        if (!e.path.empty() && e.path.back() == '/')
            continue;
        if (!safePath(e.path) || (e.method != 0 && e.method != 8) || e.size > MAX_PACKAGE)
            return false;
        entries.push_back(e);
    }
    return true;
}

bool extract(FILE* zip, const Entry& e, const std::string& target)
{
    unsigned char head[30];
    if (std::fseek(zip, e.offset, SEEK_SET) != 0 || std::fread(head, 1, 30, zip) != 30 || le(head, 4) != 0x04034b50)
        return false;
    std::fseek(zip, le(head + 26, 2) + le(head + 28, 2), SEEK_CUR);
    File out = openFile(target, "wb");
    if (!out)
        return false;

    std::vector<unsigned char> in(CHUNK), data(CHUNK);
    z_stream z {};
    if (e.method == 8 && inflateInit2(&z, -MAX_WBITS) != Z_OK)
        return false;
    uint32_t left = e.packed, written = 0;
    uLong crc = crc32(0, nullptr, 0);
    bool ok = true, finished = e.method == 0;
    while (ok && left > 0)
    {
        const std::size_t want = std::min<std::size_t>(left, in.size());
        if (std::fread(in.data(), 1, want, zip) != want)
        {
            ok = false;
            break;
        }
        left -= want;
        const auto save = [&](const unsigned char* bytes, std::size_t n)
        {
            written += n;
            crc = crc32(crc, bytes, n);
            ok  = written <= e.size && std::fwrite(bytes, 1, n, out.get()) == n;
        };
        if (e.method == 0)
        {
            save(in.data(), want);
            continue;
        }
        z.next_in  = in.data();
        z.avail_in = want;
        do
        {
            z.next_out    = data.data();
            z.avail_out   = data.size();
            const int ret = inflate(&z, Z_NO_FLUSH);
            if (ret != Z_OK && ret != Z_STREAM_END && ret != Z_BUF_ERROR)
                ok = false;
            else
                save(data.data(), data.size() - z.avail_out);
            finished = ret == Z_STREAM_END;
        } while (ok && !finished && z.avail_out == 0);
    }
    if (e.method == 8)
        inflateEnd(&z);
    return ok && finished && written == e.size && crc == e.crc && closeWritten(out);
}

struct Download
{
    std::string* text = nullptr;
    FILE* file        = nullptr;
    EVP_MD_CTX* hash  = nullptr;
    uint64_t limit = 0, done = 0;
    int shown = -1;
    const std::function<void(int)>* progress = nullptr;
};

size_t receive(char* data, size_t one, size_t count, void* user)
{
    auto* d        = static_cast<Download*>(user);
    const size_t n = one * count;
    d->done += n;
    if (d->done > d->limit)
        return 0;
    if (d->text)
        d->text->append(data, n);
    if (d->file && std::fwrite(data, 1, n, d->file) != n)
        return 0;
    if (d->hash)
        EVP_DigestUpdate(d->hash, data, n);
    if (d->progress)
    {
#if defined(__PSV__)
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
#endif
        const int percent = static_cast<int>(d->done * 100 / d->limit);
        if (percent != d->shown)
            (*d->progress)(d->shown = percent);
    }
    return n;
}

bool get(const std::string& url, Download& d)
{
    std::unique_ptr<CURL, void (*)(CURL*)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl)
        return false;
    CURL* c = curl.get();
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_CAINFO, VOLANTIS_CA);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "Volantis");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
    if (url.rfind("https://", 0) == 0)
    {
        curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
        curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    }
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1024L); // Slow is fine, stuck is not
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &d);
    const CURLcode code = curl_easy_perform(c);
    if (code != CURLE_OK)
        vita_log::warning("[Update] Download failed: %s", curl_easy_strerror(code));
    return code == CURLE_OK;
}

int readAttempts(const std::string& folder)
{
    int n     = 0;
    File file = openFile(folder + "/attempts.txt", "rb");
    return file && std::fscanf(file.get(), "%d", &n) == 1 ? n : 0;
}

}

namespace update
{

bool parseRelease(const std::string& text, const std::string& language, Release& release)
{
    std::map<std::string, std::string> values;
    std::stringstream in(text);
    for (std::string line; std::getline(in, line);)
    {
        line.erase(line.find_last_not_of("\r ") + 1);
        if (const auto at = line.find('='); at != std::string::npos)
            values[line.substr(0, at)] = line.substr(at + 1);
    }
    Release r;
    r.version = values["version"];
    r.file    = values["vita.file"];
    r.sha256  = values["vita.sha256"];
    r.size    = std::strtoull(values["vita.size"].c_str(), nullptr, 10);
    r.notes   = values[language.rfind("es", 0) == 0 ? "notes.es" : "notes.en"];
    if (numbers(r.version).empty() || r.size == 0 || r.size > MAX_PACKAGE)
        return false;
    if (r.sha256.size() != 64 || r.sha256.find_first_not_of("0123456789abcdef") != std::string::npos)
        return false;
    if (!safePath(r.file) || r.file.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_") != std::string::npos)
        return false;
    release = r;
    return true;
}

bool isNewer(const std::string& candidate, const std::string& installed)
{
    return !numbers(candidate).empty() && numbers(candidate) > numbers(installed);
}

bool findRelease(const std::string& language, Release& release)
{
    std::string text;
    Download d;
    d.text  = &text;
    d.limit = 64 * 1024;
    return get(std::string(VOLANTIS_UPDATE_URL) + "/latest/download/volantis.txt", d) && parseRelease(text, language, release);
}

bool prepare(const Release& release, const std::function<void(int)>& progress)
{
    discard(STAGING);
    bool ok = false;
    {
        File file = openFile(PACKAGE, "wb");
        std::unique_ptr<EVP_MD_CTX, void (*)(EVP_MD_CTX*)> hash(EVP_MD_CTX_new(), EVP_MD_CTX_free);
        if (!file || !hash || EVP_DigestInit_ex(hash.get(), EVP_sha256(), nullptr) != 1)
            return false;
        Download d;
        d.file     = file.get();
        d.hash     = hash.get();
        d.limit    = release.size;
        d.progress = &progress;
        ok         = get(std::string(VOLANTIS_UPDATE_URL) + "/download/v" + release.version + "/" + release.file, d) && d.done == release.size;
        ok         = closeWritten(file) && ok;

        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int length = 0;
        EVP_DigestFinal_ex(hash.get(), digest, &length);
        std::string hex;
        for (unsigned int i = 0; i < length; ++i)
        {
            char pair[3];
            std::snprintf(pair, sizeof(pair), "%02x", digest[i]);
            hex += pair;
        }
        if (ok && hex != release.sha256)
        {
            vita_log::error("[Update] The package is not the published one");
            ok = false;
        }
    }
    ok = ok && unpack(PACKAGE, STAGING);
    std::remove(PACKAGE.c_str());
    return ok;
}

bool unpack(const std::string& package, const std::string& folder)
{
    File zip = openFile(package, "rb");
    std::vector<Entry> entries;
    if (!zip || !readEntries(zip.get(), entries))
        return false;
    if (std::none_of(entries.begin(), entries.end(), [](const Entry& e) { return e.path == "eboot.bin"; }))
        return false;
    mkdir(folder.c_str(), 0777);
    std::string list;
    for (const auto& e : entries)
    {
        makeParents(folder, e.path);
        if (!extract(zip.get(), e, folder + "/" + e.path))
        {
            vita_log::error("[Update] Could not unpack %s", e.path.c_str());
            return false;
        }
        list += e.path + "\n";
    }
    // The list appears at once and last: without it there is nothing to install.
    File file = openFile(folder + "/ready.tmp", "wb");
    if (!file || std::fwrite(list.data(), 1, list.size(), file.get()) != list.size() || !closeWritten(file))
        return false;
    std::remove((folder + "/ready.txt").c_str());
    return std::rename((folder + "/ready.tmp").c_str(), (folder + "/ready.txt").c_str()) == 0;
}

bool install(const std::string& folder, const std::string& app)
{
    const auto files = readList(folder);
    if (std::find(files.begin(), files.end(), "eboot.bin") == files.end())
        return false;
    for (const auto& path : files)
    {
        if (path == "eboot.bin")
            continue;
        makeParents(app, path);
        if (!copyFile(folder + "/" + path, app + "/" + path))
            return false;
    }
    const std::string fresh = app + "/eboot.new", eboot = app + "/eboot.bin";
    if (!copyFile(folder + "/eboot.bin", fresh))
        return false;
    if (std::rename(fresh.c_str(), eboot.c_str()) != 0) // The console does not replace on rename
    {
        std::remove(eboot.c_str());
        if (std::rename(fresh.c_str(), eboot.c_str()) != 0 && !copyFile(folder + "/eboot.bin", eboot))
            return false;
    }
    discard(folder);
    return true;
}

void installPending()
{
#if defined(__PSV__)
    if (readList(STAGING).empty())
        return;
    const int attempts = readAttempts(STAGING);
    if (attempts >= MAX_ATTEMPTS)
    {
        vita_log::error("[Update] Given up after %d attempts", attempts);
        discard(STAGING);
        return;
    }
    if (File file = openFile(STAGING + "/attempts.txt", "wb"))
        std::fprintf(file.get(), "%d", attempts + 1);
    sceAppMgrUmount("app0:"); // Otherwise the app's own files cannot be replaced
    const bool ok = install(STAGING, VOLANTIS_APP);
    vita_log::info("[Update] Installed: %d", ok ? 1 : 0);
    restart();
#endif
}

void restart()
{
#if defined(__PSV__)
    sceAppMgrLoadExec("app0:eboot.bin", nullptr, nullptr);
    sceKernelExitProcess(0);
#endif
}

}
