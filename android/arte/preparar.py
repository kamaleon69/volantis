"""Prepara los grabados y el icono a partir de los bocetos.  Uso: python3 preparar.py CARPETA_BOCETOS/fuente"""
import sys
from pathlib import Path
from PIL import Image

origen = Path(sys.argv[1])
res = Path(__file__).parent.parent / 'app/src/main/res'
sueltos = res / 'drawable-nodpi'
letras = res / 'font'
sueltos.mkdir(exist_ok=True)
letras.mkdir(exist_ok=True)

for nombre, salida in {'bg3': 'fondo_fuego', 'bgice': 'fondo_hielo'}.items():
    im = Image.open(origen / f'{nombre}.jpg').convert('RGB')
    im.resize((1600, round(im.height * 1600 / im.width)), Image.LANCZOS).save(sueltos / f'{salida}.jpg', quality=80, optimize=True)

arcos = {'o_dragon': 'despertar', 'i_cuervo': 'cuervo_hielo', 'i_ajustes': 'fragua_hielo', 'o_juegos': 'juegos', 'o_arena': 'arena',
         'o_ciudadela': 'ciudadela', 'o_mandos': 'mandos', 'o_cuervo': 'cuervo', 'o_ajustes': 'fragua', 'k1': 'relleno'}
for nombre, salida in arcos.items():
    im = Image.open(origen / f'{nombre}.jpg').convert('RGB')
    proporcion = 132 / 186
    ancho = min(im.width, round(im.height * proporcion)); alto = min(im.height, round(ancho / proporcion))
    x, y = (im.width - ancho) // 2, (im.height - alto) // 2
    im.crop((x, y, x + ancho, y + alto)).resize((396, 558), Image.LANCZOS).save(sueltos / f'arco_{salida}.jpg', quality=82, optimize=True)

# Icono: el arco de noche. El círculo elegido ocupa los 72 dp centrales de los 108 del icono adaptable.
logo = Image.open(origen / 'logo_src.png').convert('RGB')
lado = 1776
cuadro = Image.new('RGB', (lado, lado), logo.getpixel((1745, 40)))
cuadro.paste(logo, (-(2331 - lado // 2), -(620 - lado // 2)))
for carpeta, px in {'mdpi': 108, 'hdpi': 162, 'xhdpi': 216, 'xxhdpi': 324, 'xxxhdpi': 432}.items():
    d = res / f'mipmap-{carpeta}'
    for viejo in d.glob('ic_launcher*'):
        viejo.unlink()
    cuadro.resize((px, px), Image.LANCZOS).save(d / 'ic_launcher_foreground.webp', quality=90)
centro = cuadro.crop((lado // 6, lado // 6, lado * 5 // 6, lado * 5 // 6))
centro.resize((512, 512), Image.LANCZOS).save(Path(__file__).parent / 'icono-vista.png')

for nombre, salida in {'Bodoni.ttf': 'bodoni.ttf', 'Ysabeau.ttf': 'ysabeau.ttf'}.items():
    (letras / salida).write_bytes((origen / 'f' / nombre).read_bytes())
