#!/usr/bin/env python3
"""Builds the 3DS asset pack from the player's copy of the game.

usage: convert.py <game folder> <output folder> <decode tool> <tex3ds tool> [background image]

The background image is optional: a screenshot of the bar, without Fam, taken by the player.

The game is only read. Nothing is downloaded. The result is for personal use only.
"""
import os
import re
import struct
import subprocess
import sys
import tempfile
import threading
from concurrent.futures import ThreadPoolExecutor
from functools import partial

from iostore import IoStore
from package import Package
import sound
from scene import Scene
from pak import Pak
from texture import to_dds

LANGUAGES = {'en': 1, 'fr': 5, 'es': 10}  # code -> position among the game's languages (10: Spanish from Spain)
LANGUAGE_COUNT = 15
GREEN = 'colorkey=0x14ff09:0.32:0.06,despill=type=green'

FAM = {  # pose: (video, second)
    'fam_idle': ('T_FAM_STANDBY_A_TYPEA_01', 0.5),
    'fam_drink': ('T_FAM_DRINK_A_TYPEA_01', 0.5),
    'fam_win': ('T_FAM_STANDBY_A_TYPEA_15', 0.5),
    'fam_lose': ('T_FAM_PUKE_A_03', 0.5),
}
# Animations: name -> (videos, frames/s, start, max duration, format). The console reads data/anim.txt.
# Videos joined by + are played one after the other; start and max duration apply to each one.
# `make movies` lists the game's videos and their length.
ANIMATIONS = {
    'fam_idle': ('T_FAM_STANDBY_A_TYPEA_01', 12, 0, 2, 'fam'),
    'fam_idle_2': ('T_FAM_STANDBY_A_TYPEA_MABATAKI', 12, 0, 2, 'fam'),  # fam_idle with a blink
    'fam_drunk': ('T_FAM_STANDBY_A_TYPEB', 12, 0, 1, 'fam'),
    'fam_toast': ('T_FAM_CHEERS_A_TYPEA', 12, 0, 1, 'fam'),
    'fam_drink': ('T_FAM_DRINK_A_TYPEA_01', 12, 0, 3.3, 'fam'),
    'fam_win': ('T_FAM_WIN_A_TYPEB', 12, 0, 0.5, 'fam'),
    # Her defeat, one of the variants at random (fam_lose_3... are taken too). The four videos go in pairs by
    # their drawing, and none continues the previous one.
    'fam_lose': ('T_FAM_PUKE_A_03+T_FAM_PUKE_A_04', 12, 0, 6, 'fam'),    # holds it in, loses control: 6 s
    'fam_lose_2': ('T_FAM_PUKE_A_05+T_FAM_PUKE_A_06', 12, 0, 6, 'fam'),  # black stream, black splashes: 6.5 s
    'player_puke': ('T_PLAYER_BLOODVOMIT_A', 8, 0, 3, 'card'),
    'card_010': ('T_PLAYER_LIGHTER_A', 8, 0, 3.4, 'card'),
    'card_020': ('T_PLAYER_TWOHAND_A', 8, 0, 6, 'card'),
    'card_030': ('T_PLAYER_ICEPICK_A', 8, 0, 3.4, 'card'),
    'title': ('T_PRERENDER_TITLE', 8, 0, 3.7, 'full'),
}
# Souls to find in the room: animation -> images of the game.
GHOSTS = {'soul_card': 'T_GHOST_A_01_NormalTrick', 'soul_strength': 'T_GHOST_A_02_PassiveNormal', 'soul_passing': 'T_GHOST_A'}
# Supported souls: name in the game -> (effect in progress.txt, animation).
# The others give drinks and cards that the port does not have yet.
SOULS = {
    **{f'Unique_Dareka0{i}': 'card_level' for i in (1, 2, 3)},
    **{f'Unique_{name}01': 'max_alcohol' for name in ('Charity', 'Courage', 'Faith', 'Hope', 'Justice', 'Order', 'Prudence')},
    'Common_Drunkard01': 'next_max_alcohol', 'Common_Miser01': 'next_coins', 'Common_Blessed01': 'next_cards',
}
# Texts copied to data/text_<language>.txt: table -> key prefixes.
TEXTS = {
    'Bar_Femme': ('BAR_F_',), 'BarTalk': ('BAR_TALK_PHASE',), 'Bar_Souls': ('SOULS_',), 'SoulsSkill': ('SOULS_',),
    'UI': ('SYS_05BTN_CHO_0', 'SYS_05BTN_DRK_', 'SYS_05BTN_MNU_0', 'SYS_BAR_', 'SYS_05BTN_TURN_'),
    'Help': ('HELP_050_',), 'Trick': ('SYS_00TRK_01_', 'SYS_00TRK_02_', 'SYS_00TRK_03_'),
}
# format -> (ffmpeg filter, frames per 1024x1024 sheet)
FORMATS = {
    'fam': (f'crop=ih:ih,scale=400:400,format=rgba,{GREEN},scale=200:200:flags=area', 25),
    'card': (f'crop=ih*5/3:ih,scale=480:288,format=rgba,{GREEN},scale=240:144:flags=area', 28),
    'full': ('crop=ih*5/3:ih,scale=400:240:flags=area,format=rgb24', 8),
}
CARDS = {10: 'T_CARD_I_00_Check_010_LEVEL1', 20: 'T_CARD_I_00_Twohand_020_LEVEL1',
         30: 'T_CARD_I_01_Cooldown_030_LEVEL1'}
DRINKS = {10: 'T_BOTTLE_I_00_Hellmouth_010', 20: 'T_BOTTLE_I_00_Hellquila_020'}
# Sounds: name in the port -> (sounds of the game, gain in dB). Sounds joined by | are variants, played at random.
# The console keeps the effects in memory, in mono, and loops the music, read from the SD card as it plays.
# Names the port plays: docs/DESIGN.md, section 4. `make sounds` lists the game's sounds.
EFFECTS = {
    'cursor': ('FocusButton', 0), 'confirm': ('ClickButton', 0), 'cancel': ('CancelSelected', 0),
    'card_draw': ('TakeTrickCard', 0), 'card_play': ('TrickCardServe', 0),
    'glasses': ('PutGlass', 0), 'glass_take': ('SelectGlass', 0), 'reveal': ('JudgeBottleSlotin', 0),
    'cheers': ('CheersReaction', 0), 'drink': ('Drinking', 0), 'coin': ('GainCoins', 0),
    'fam_puke': ('LEVEL4_OVERKILL_PUKE_SE', 0),  # 5.5 s, like her defeats
    'player_puke': ('PlayerVomit', 0),
    'fam_laugh': ('BATTLE_WIN_PHASE000_000|BATTLE_WIN_PHASE000_010|BATTLE_WIN_PHASE000_020', 0),  # her voice
    'win': ('ChallengeBonus', 0), 'lose': ('Playerlimit', 0), 'soul': ('Soul_Gain', 0),
}
# Which track plays where in the game is a guess: `make sound-files SOUNDS=bgm` to listen to them.
MUSIC = {'title': ('bgm010', 0), 'bar': ('bgm020-1', 0), 'battle': ('bgm030-1', 0)}


def ffmpeg(*args, data=None):
    subprocess.run(['ffmpeg', '-v', 'error', '-y', *args], input=data, check=True)


class Converter:
    def __init__(self, game, out, decoder, tex3ds, tmp, background=None):
        self.background = background
        base = os.path.join(game, 'PUKEY_GODDESS_SHOT_TRICK/Content/Paks/PUKEY_GODDESS_SHOT_TRICK-Windows')
        self.store, self.pak = IoStore(base, decoder), Pak(base + '.pak')
        self.paths = {os.path.basename(p): p for p in self.store.files if '/Bacchus/' in p}
        self.movies = {os.path.basename(p): p for p in self.pak.files}
        self.lock = threading.Lock()  # only one read at a time in the archive
        self.out, self.decoder, self.tex3ds, self.tmp = out, decoder, tex3ds, tmp
        os.makedirs(out + '/gfx', exist_ok=True)
        os.makedirs(out + '/data', exist_ok=True)
        os.makedirs(out + '/anim', exist_ok=True)

    def asset(self, name):
        return self.store.read(self.paths[name + '.uasset'])

    def movie(self, name):
        with self.lock:
            return self.pak.read(self.movies[name + '.mp4'])

    def file(self, name):
        return os.path.join(self.tmp, name)

    def texture(self, name, size):
        """Decodes a texture (short name or package), fits it in a square of `size` pixels, returns the .png."""
        with self.lock:
            if '/' in name:
                dds = to_dds(self.read_package(name), lambda: self.read_package(name, '.ubulk'))
                name = name.strip('/').replace('/', '-')
            else:
                dds = to_dds(self.asset(name), lambda: self.store.read(self.paths[name + '.ubulk']))
        height, width = struct.unpack_from('<II', dds, 12)
        png = self.file(name + '.png')
        scale = f'format=rgba,scale={size}:{size}:force_original_aspect_ratio=decrease:flags=area'
        if struct.unpack_from('<I', dds, 128)[0] == 98:
            pixels = subprocess.run([self.decoder, 'bc7', str(width), str(height)], input=dds[148:],
                                    stdout=subprocess.PIPE, check=True).stdout
            ffmpeg('-f', 'rawvideo', '-pix_fmt', 'rgba', '-s', f'{width}x{height}', '-i', '-',
                   '-vf', scale, '-frames:v', '1', png, data=pixels)
        else:
            with open(self.file(name + '.dds'), 'wb') as f:
                f.write(dds)
            ffmpeg('-i', self.file(name + '.dds'), '-vf', scale, '-frames:v', '1', png)
        return png

    def trim(self, png):
        """Removes the transparent borders."""
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', png, '-f', 'rawvideo', '-pix_fmt', 'rgba', '-'],
                             stdout=subprocess.PIPE, check=True).stdout
        with open(png, 'rb') as f:
            width, height = struct.unpack('>II', f.read(24)[16:])
        alpha = raw[3::4]
        rows = [y for y in range(height) if max(alpha[y * width:(y + 1) * width]) > 24]
        cols = [x for x in range(width) if max(alpha[x::width]) > 24]
        if not rows:
            raise ValueError('empty image: ' + png)
        out = png[:-4] + '_trimmed.png'
        ffmpeg('-i', png, '-vf', f'crop={cols[-1] - cols[0] + 1}:{rows[-1] - rows[0] + 1}:{cols[0]}:{rows[0]}', out)
        return out

    def t3x(self, png, name):
        subprocess.run([self.tex3ds, '-f', 'auto-etc1', '-z', 'auto', '-o', f'{self.out}/gfx/{name}.t3x', png],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    # --- images

    def fam(self):
        for pose, (movie, second) in FAM.items():
            mp4, png = self.file('m.mp4'), self.file(pose + '.png')
            with open(mp4, 'wb') as f:
                f.write(self.movie(movie))
            ffmpeg('-ss', str(second), '-i', mp4, '-vf',
                   f'crop=ih:ih,scale=512:512,format=rgba,{GREEN},scale=256:256:flags=area', '-frames:v', '1', png)
            self.t3x(png, pose)

    def animation(self, item):
        name, (movies, fps, start, length, kind) = item
        graph, per_sheet = FORMATS[kind]
        mp4, frames = self.file(name + '.mp4'), []
        for movie in movies.split('+'):  # the frames of the next video follow those of the previous one
            with open(mp4, 'wb') as f:
                f.write(self.movie(movie))
            ffmpeg('-ss', str(start), '-t', str(length), '-i', mp4, '-vf', f'fps={fps},{graph}', '-pix_fmt',
                   'rgb24' if kind == 'full' else 'rgba', '-start_number', str(len(frames) + 1),
                   self.file(name + '_%03d.png'))
            frames = sorted(f for f in os.listdir(self.tmp) if re.fullmatch(re.escape(name) + r'_\d{3}\.png', f))
        sheets = [frames[i:i + per_sheet] for i in range(0, len(frames), per_sheet)]
        for number, sheet in enumerate(sheets):
            subprocess.run([self.tex3ds, '--atlas', '-f', 'etc1' if kind == 'full' else 'etc1a4', '-z', 'auto',
                            '-o', f'{self.out}/anim/{name}_{number}.t3x', *map(self.file, sheet)],
                           check=True, stdout=subprocess.DEVNULL)
        return f'{name} {fps} {len(sheets)}'

    def flame(self, pool):
        """Candle flame: 12 frames in a 700 square, cropped to the flame."""
        def frame(number):
            png = self.file(f'flame_{number:02d}.png')
            ffmpeg('-i', self.texture(f'T_FIRE_A_TYPEA_LOOP_{number:04d}', 700), '-vf',
                   'crop=64:300:317:374,scale=14:64:flags=area', png)
            return png
        images = list(pool.map(frame, range(1, 24, 2)))
        subprocess.run([self.tex3ds, '--atlas', '-f', 'rgba4', '-z', 'auto', '-o', f'{self.out}/anim/flame_0.t3x',
                        *images], check=True, stdout=subprocess.DEVNULL)
        return 'flame 12 1'

    def ghost(self, item):
        name, source = item
        images = []
        for number in range(1, 23, 3):
            png = self.file(f'{name}_{number:02d}.png')
            ffmpeg('-i', self.texture(f'{source}_{number:04d}', 256), '-vf', 'scale=120:120:force_original_aspect_ratio=decrease:flags=area', png)
            images.append(png)
        subprocess.run([self.tex3ds, '--atlas', '-f', 'etc1a4', '-z', 'auto', '-o', f'{self.out}/anim/{name}_0.t3x', *images],
                       check=True, stdout=subprocess.DEVNULL)
        return f'{name} 8 1'

    def animation_steps(self, pool):
        """One function per animation. Each returns its line of data/anim.txt. The site distributes them itself."""
        return [*(partial(self.animation, item) for item in ANIMATIONS.items()), partial(self.flame, pool),
                *(partial(self.ghost, item) for item in GHOSTS.items())]

    def write_animations(self, lines):
        with open(self.out + '/data/anim.txt', 'w', encoding='utf-8') as f:
            f.write('# name, frames per second, number of sheets\n' + '\n'.join(lines) + '\n')

    def animations(self):
        with ThreadPoolExecutor(4) as pool:
            self.write_animations(list(pool.map(lambda step: step(), self.animation_steps(pool))))

    def steps(self):
        return [('Fam', self.fam), ('animations', self.animations), ('scenery', self.bar), ('3D bar', self.bar_3d),
                ('glasses, bottles and cards', self.items), ('rules', self.rules),
                ('progression', self.progression), ('texts', self.write_texts), ('sounds', self.sounds)]

    def bar(self):
        """The game's scenery is in 3D: a background is composed from its textures."""
        if self.background:
            picture = self.file('background.png')
            ffmpeg('-i', self.background, '-vf', 'scale=400:240:force_original_aspect_ratio=increase:flags=area,'
                   'crop=400:240,format=rgb24', '-frames:v', '1', picture)
            self.t3x(picture, 'background')
            self.table()
            return
        wall, wood = self.texture('T_Wall02_C', 128), self.texture('T_Ceilingbeam01_C', 128)
        bottles = [self.trim(self.texture(f'T_CenterTopBottle_{side}0{i}', 512))
                   for side in ('Rear', 'Front') for i in (1, 2, 3)]
        inputs = []
        for path in [wall, wood] + bottles:
            inputs += ['-i', path]
        graph = ('color=black:s=400x240,format=rgba[c];'
                 '[0]scale=100:100,split=2[w0][w1];[w0][w1]hstack,split=2[w2][w3];[w2][w3]hstack,split=3[a][b][d];'
                 '[a][b][d]vstack=3,crop=400:240:0:0,eq=brightness=-0.08:saturation=0.8[wall];'
                 '[1]scale=400:7,split=3[s0][s1][s2];[c][wall]overlay[v];')
        last = 'v'
        for row, floor in enumerate((58, 110, 162)):
            for column in range(3):
                for layer in (0, 1):  # bottles at the back, then in front
                    index = 2 + layer * 3 + (row + column) % 3
                    tag, out = f'b{row}{column}{layer}', f'o{row}{column}{layer}'
                    dark = 'eq=brightness=-0.22' if layer == 0 else 'eq=brightness=-0.06'
                    x, height = 4 + column * 133 + (6 if layer == 0 else 0), 40 if layer == 0 else 36
                    graph += (f'[{index}]scale=122:{height},format=rgba,{dark}[{tag}];'
                              f'[{last}][{tag}]overlay={x}:{floor - height}[{out}];')
                    last = out
            graph += f'[{last}][s{row}]overlay=0:{floor}[r{row}];'
            last = f'r{row}'
        # An input can only be used once in an ffmpeg graph: the bottles are duplicated.
        for index in range(2, 8):
            uses = graph.count(f'[{index}]scale')
            copies = ''.join(f'[i{index}_{k}]' for k in range(uses))
            for k in range(uses):
                graph = graph.replace(f'[{index}]scale', f'[i{index}_{k}]scale', 1)
            graph = f'[{index}]split={uses}{copies};' + graph
        picture = self.file('background.png')
        ffmpeg(*inputs, '-filter_complex', graph + f'[{last}]format=rgb24[z]', '-map', '[z]', '-frames:v', '1', picture)
        self.t3x(picture, 'background')
        self.table()

    def read_package(self, name, extension='.uasset'):
        """Bytes of a package given by its Unreal name (/Game/..., /Engine/...), or None."""
        path = name.replace('/Game/', 'PUKEY_GODDESS_SHOT_TRICK/Content/', 1).replace('/Engine/', 'Engine/Content/', 1)
        path += extension
        return self.store.read(path) if path in self.store.files else None

    def bar_3d(self):
        """The bar's real scene, reduced by build/decor to what the player sees."""
        if self.background:
            return
        scene = Scene(self.read_package)
        for level in ('Env', 'Prop', 'Light_MainGame'):
            package = Package(self.store.read(self.paths[f'LV_Sandbox_MainGame_{level}.umap']))
            scene.add(package)
            scene.add_flames(package)

        def picture(item):
            number, (name, _) = item
            png = self.file(f'bar_{number:02d}.png')
            cutout = name is not None and '/T_Center' in name or name is not None and '/T_Side' in name
            size = 512 if name and name.endswith('T_Shelf01_C') else 256 if name and ('_C' in name or cutout) else 128
            if name is None:
                ffmpeg('-f', 'lavfi', '-i', 'color=white:s=8x8', '-frames:v', '1', png)
                size = 8
            else:
                source = self.texture(name, 1024)
                ffmpeg('-i', source, '-vf', f'scale={size}:{size}:flags=area', png)
            subprocess.run([self.tex3ds, '-f', 'etc1a4' if cutout else 'etc1', '-m', 'box', '-z', 'auto',
                            '-o', f'{self.out}/gfx/bar_{number:02d}.t3x', png], check=True, stdout=subprocess.DEVNULL)
            return subprocess.run(['ffmpeg', '-v', 'error', '-i', png, '-vf', 'scale=256:256:flags=area', '-f',
                                   'rawvideo', '-pix_fmt', 'rgba', '-'], stdout=subprocess.PIPE, check=True).stdout

        with ThreadPoolExecutor(6) as pool:
            pictures = list(pool.map(picture, enumerate(scene.textures)))
        scene.write(self.file('scene.bin'), pictures, 256)
        subprocess.run([os.path.join(os.path.dirname(self.decoder), '../../decor'), self.file('scene.bin'),
                        self.out + '/gfx/bar.m3d', self.out + '/../bar-preview.ppm'], check=True)
        subprocess.run([os.path.join(os.path.dirname(self.decoder), '../../room'), self.file('scene.bin'),
                        self.out + '/gfx/room.m3d'], check=True)
        # The textures of objects that are never visible do not go on the SD card.
        with open(self.out + '/gfx/bar.m3d', 'rb') as f:
            batches = struct.unpack('<5I5f', f.read(40))[2]
            used = {struct.unpack('<4I', f.read(16))[0] for _ in range(batches)}
        with open(self.out + '/gfx/room.m3d', 'rb') as f:
            batches = struct.unpack('<5I4i4f', f.read(52))[1]
            used |= {struct.unpack('<4I4f', f.read(32))[0] for _ in range(batches)}
        for number in set(range(len(scene.textures))) - used:
            os.remove(f'{self.out}/gfx/bar_{number:02d}.t3x')

    def table(self):
        table = self.file('table.png')
        ffmpeg('-i', self.texture('T_Table01_C', 512), '-vf',
               'crop=iw:iw/5,scale=400:80,format=rgb24,eq=brightness=-0.04,'
               'drawbox=0:0:400:3:color=0xffd0a0@0.45:t=fill', '-frames:v', '1', table)
        self.t3x(table, 'table')

    def items(self):
        self.t3x(self.trim(self.texture('T_GLASS_A_TYPEB_0001', 512)), 'glass_hidden')
        self.t3x(self.trim(self.texture('BACCHUS_logo_mihon_JP_fix', 512)), 'logo')
        self.t3x(self.trim(self.texture('T_FAM_STAND1_I_TYPEA', 512)), 'fam_standing')
        for number, name in DRINKS.items():
            self.t3x(self.trim(self.texture(name, 256)), f'drink_{number:03d}')
        for number, name in CARDS.items():
            self.t3x(self.texture(name, 200), f'card_{number:03d}')

    # --- sounds

    def sounds(self):
        """audio/<name>.wav and audio/music/<name>.wav, in IMA ADPCM at 32 kHz: 4 bits per sample, decoded by
        the console as it plays. Variants: <name>-2.wav, <name>-3.wav..."""
        packages = {os.path.basename(p)[:-7]: p for p in self.store.files if p.endswith('.uasset')}
        for folder, table, channels in (('audio', EFFECTS, 1), ('audio/music', MUSIC, 2)):
            if table:
                os.makedirs(f'{self.out}/{folder}', exist_ok=True)
            for name, (sources, gain) in table.items():
                for number, source in enumerate(sources.split('|'), 1):
                    if source not in packages:
                        raise ValueError(f'sound missing from the game: {source}')
                    path = packages[source]
                    data = sound.readable(sound.payload(self.store.read(path), lambda extension: self.store.read(path[:-7] + extension)))
                    extension = sound.extension(data)
                    if not extension:
                        raise ValueError(f'sound in a format that cannot be read yet: {source}')
                    encoded = self.file(source + extension)
                    with open(encoded, 'wb') as f:
                        f.write(data)
                    variant = f'-{number}' if number > 1 else ''
                    ffmpeg('-i', encoded, '-vn', '-ac', str(channels), '-ar', '32000', '-af', f'volume={gain}dB',
                           '-c:a', 'adpcm_ima_wav', f'{self.out}/{folder}/{name}{variant}.wav')

    # --- rules

    def texts(self, table, language='en'):
        """Key -> text of a translation table, in one language."""
        b, found, p = self.asset(table), [], 0
        while p < len(b) - 4:
            n, = struct.unpack_from('<i', b, p)
            size = n if n > 0 else -2 * n
            end = p + 4 + size
            if 1 < abs(n) < 3000 and end <= len(b):
                raw = b[p + 4:end]
                try:
                    text = raw.decode('ascii' if n > 0 else 'utf-16le')
                except UnicodeDecodeError:
                    text = ''
                if text.endswith('\0') and text.count('\0') == 1:
                    found.append(text[:-1])
                    p = end
                    continue
            p += 1
        # Key then 15 texts. A misread entry shows by its distance to the next key: it is ignored.
        keys = [i for i, text in enumerate(found) if re.fullmatch(r'[A-Z][A-Z0-9]*(_[A-Z0-9-]+)+', text)]
        return {found[i]: found[i + 1 + LANGUAGES[language]] for i, end in zip(keys, keys[1:] + [len(found)]) if end - i == LANGUAGE_COUNT + 1}

    def write_texts(self):
        for code in LANGUAGES:
            lines = ['# Game texts, taken from your copy. Do not distribute.']
            for table, prefixes in TEXTS.items():
                for key, text in self.texts('DA_LocalizeTextData_' + table, code).items():
                    if key.startswith(prefixes) and text:
                        for sign, letters in zip('ⅠⅡⅢⅣⅤ', ('I', 'II', 'III', 'IV', 'V')):  # missing from the console's font
                            text = text.replace(sign, letters)
                        lines.append(f'{key} ' + text.replace('\r', '').replace('\n', '\\n'))
            drinks, tricks = (self.texts('DA_LocalizeTextData_' + t, code) for t in ('Drink', 'Trick'))
            lines += [f'DRINK_{number:03d} ' + drinks[f'SYS_02BOT_{number}_00'] for number in DRINKS]
            lines += [f'CARD_{number:03d} ' + tricks[f'SYS_00TRK_{index:02d}_00'] for index, number in enumerate(CARDS, 1)]
            with open(f'{self.out}/data/text_{code}.txt', 'w', encoding='utf-8') as f:
                f.write('\n'.join(lines) + '\n')

    def soul(self, name, effect):
        """`soul` line: price and value read from the game's object."""
        package = Package(self.asset('DA_Soul_' + name))
        body = package.body(package.exports[-1])
        key = 'SOULS_' + name.upper()
        tail = body[body.rindex(b'_020\0') + 5:]
        price, = struct.unpack_from('<i', tail, 40)
        if effect == 'card_level':
            level = struct.unpack_from('<i', tail, len(tail) - 8)[0] + 1
            before = f' SOULS_UNIQUE_DAREKA{level - 2:02d}' if level > 2 else ''
            values, good = f'{level}{before}', 2 <= level <= 4
        elif effect == 'next_coins':
            factor, = struct.unpack_from('<f', tail, len(tail) - 8)
            values, good = f'{factor:.0f}', 1 < factor < 10
        elif effect == 'next_cards':
            easier, more = struct.unpack_from('<2i', tail, 46)
            values, good = f'{more} {-easier}', 0 < more < 6 and -20 < easier < 0
        else:
            value, = struct.unpack_from('<i', tail, len(tail) - 8)
            values, good = str(value), 0 < value < 50
        if not good or not 0 < price < 1000:
            raise ValueError(f'unexpected soul ({name}): unsupported version of the game')
        return f'soul {key} {price} {effect} {values}'

    def progression(self):
        lines = [PROGRESS_HEADER, '#      exp  limit  start_cards  max_hand']
        # Level table: 8 numbers per row, zeros are flagged separately.
        package = Package(self.asset('DT_PlayerLevelStatus'))
        body, p, rows = package.body(package.exports[0]), 14, {}
        count, = struct.unpack_from('<I', body, 10)
        for _ in range(count):
            name, number, header = struct.unpack_from('<IIH', body, p)
            p += 10
            zeros = 0
            if header & 0x80:
                zeros, p = body[p], p + 1
            row = []
            for bit in range(header >> 9):
                row.append(0 if zeros >> bit & 1 else struct.unpack_from('<i', body, p)[0])
                p += 0 if zeros >> bit & 1 else 4
            rows[int(package.names[name]) if not number else number - 1] = row
        for number in sorted(rows):
            exp, _, limit, _, _, _, start, most = rows[number]
            lines.append(f'level {exp} {limit} {start} {most}')
        lines.append('\n#      level  fam_limit')
        for level in range(1, 5):
            package = Package(self.asset(f'DA_GameLevel_{level:02d}'))
            for m in re.finditer(rb'\x80\x09\x0b(....)', package.body(package.exports[0]), re.S):
                lines.append(f'round {level} {struct.unpack("<i", m[1])[0]}')
        lines.append('\n#   id  price  effect  value  soul to swallow first')
        lines += [self.soul(name, effect) for name, effect in SOULS.items()]
        # Spots where the game places its souls, in the bar room only.
        lines.append('\n# Closed doors: x y z and displayed text')
        lines += ['door -400 22 110 SYS_BAR_TOILET_DOOR', 'door 430 10 110 SYS_BAR_DOOR']
        lines.append('\n#    x y z, in centimeters')
        package = Package(self.store.read(self.paths['LV_Sandbox_MainGame_InteractObject.umap']))
        for export in package.exports:
            if export['name'] != 'DefaultSceneRoot' or export['outer'] >= len(package.exports):
                continue
            if not package.exports[export['outer']]['name'].startswith('BP_InteractObjectReward_C'):
                continue
            body = package.body(export)
            for at in range(len(body) - 23):
                x, y, z = struct.unpack_from('<3d', body, at)
                if all(v == 0 or 0.1 < abs(v) < 3000 for v in (x, y, z)) and (x != 0) + (y != 0) + (z != 0) >= 2:
                    if -440 < x < 420 and -200 < y < 130 and 40 < z < 260:
                        lines.append(f'place {x:.1f} {y:.1f} {z:.1f}')
                    break
        with open(self.out + '/data/progress.txt', 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')

    def rules(self):
        drinks, tricks = self.texts('DA_LocalizeTextData_Drink'), self.texts('DA_LocalizeTextData_Trick')
        deck = self.asset('DA_DeckTemplate00')
        _, *copies = struct.unpack_from('<3i', deck, struct.unpack_from('<I', deck, 4)[0] + 2)
        lines = [HEADER]
        for (number, _), count in zip(DRINKS.items(), copies):
            key = f'SYS_02BOT_{number}_00'
            b = self.asset(f'DA_Drink_{number:04d}')
            alcohol, = struct.unpack_from('<i', b, b.rindex(key.encode()) + len(key) + 1)
            if not (0 < alcohol < 20 and 0 < count < 20):
                raise ValueError('unexpected drink data: unsupported version of the game')
            lines.append(f'drink {number:03d} {word(drinks[key])} {alcohol} 0 {count}')
        effects = ('reveal_glass 0 30 60 90', 'extra_pick 1 1 1 1 0 10 25 50', 'lower_alcohol 8 8 8 10 3 2 1 1')
        for (number, _), index, effect in zip(CARDS.items(), (1, 2, 3), effects):
            package = Package(self.asset(f'DA_SkillItemV2_{index:04d}'))
            body = package.body(next(e for e in package.exports if e['name'].startswith('DA_SkillItemV2')))
            found = [v for at in range(len(body) - 20) for n, *v in [struct.unpack_from('<5i', body, at)]
                     if n == 4 and 0 < v[0] < v[1] < v[2] < v[3] < 100]
            if len(found) != 1:
                raise ValueError('unexpected card data: unsupported version of the game')
            needed = ' '.join(map(str, found[0]))
            lines.append(f'card {number:03d} {word(tricks[f"SYS_00TRK_{index:02d}_00"])} 0 {needed} {effect}')
        with open(self.out + '/data/battle.txt', 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')


def word(text):
    return text.replace(' ', '_').replace('#', '')


HEADER = """# Made by converter/convert.py from a copy of the game. Do not distribute.
# Read from the game: drinks (name, alcohol, count), cards (name, intoxication per level, effects), 3 glasses.
# Limits, hand size and card level then come from progress.txt.
# To be confirmed by playing: the settings marked (?).
setting glasses            3
setting player_max_alcohol 15   # replaced by progress.txt
setting fam_max_alcohol    18   # replaced by progress.txt
setting bust_at_max        0    # (?) the help says "exceeds"
setting cool_off           0
setting start_tp           0
setting max_tp             0
setting start_cards        3    # replaced by progress.txt
setting draw_per_turn      1    # (?)
setting max_hand           7    # replaced by progress.txt
setting card_level         1
setting coins              0
setting coin_win_chance    0
setting double_bust_wins   0    # (?)
setting rule_every         0    # Fam's rules: not programmed yet
setting fam_sight          0    # (?)
"""


PROGRESS_HEADER = """# Made by converter/convert.py from a copy of the game. Do not distribute.
# Read from the game: levels, Fam's limits per round, souls (price (?), effect) and their places.
# Chosen for the port: coins earned and number of souls, which the game computes differently.
#       win  per_round  defeat  souls_per_win
rewards 60        10          15       3
"""


def main():
    if len(sys.argv) not in (5, 6):
        sys.exit(__doc__)
    game, out, decoder, tex3ds = sys.argv[1:5]
    with tempfile.TemporaryDirectory() as tmp:
        converter = Converter(game, out, os.path.abspath(decoder), tex3ds, tmp, *sys.argv[5:])
        for name, step in converter.steps():
            print('Converting:', name, flush=True)
            step()


if __name__ == '__main__':
    main()
