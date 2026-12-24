"""Runs converter/convert.py in the browser, unmodified.

A browser has no Python threads and no programs to start: threads become a plain loop, and
subprocess.run calls the same tools compiled to WebAssembly ("tools" module, provided by worker.js).
"""
import concurrent.futures
import os
import shutil
import subprocess
import zipfile

import tools
from pyodide.ffi import to_js

ROOT = '/w'
OUT, TMP = ROOT + '/out', ROOT + '/tmp'
SD = '3ds/pukey-3ds/assets/'


class Pool:
    def __init__(self, workers=None):
        pass

    def __enter__(self):
        return self

    def __exit__(self, *_):
        pass

    def map(self, function, *items):
        return [function(*item) for item in zip(*items)]


def run(args, input=None, stdout=None, check=False, **_):
    args = [str(a) for a in args]
    name = os.path.basename(args[0])
    result = tools.run(name, to_js(args[1:]), None if input is None else to_js(input))
    code, output, log = result.code, result.output, result.log
    output = output.to_bytes() if output is not None else b''
    if check and code:
        raise RuntimeError(f'{name} failed ({code}): {log[-600:]}')
    return subprocess.CompletedProcess(args, code, output)


concurrent.futures.ThreadPoolExecutor = Pool
subprocess.run = run

import convert  # after the two replacements

converter = None


def clear():
    for folder in (OUT, TMP):
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
    for folder in ('gfx', 'data', 'anim'):
        os.makedirs(f'{OUT}/{folder}')


def jobs():
    """(displayed name, function). The animations take longer: they are split to be shared among the workers."""
    out = []
    for name, step in converter.steps():
        if step == converter.animations:
            out += [('animations', s) for s in converter.animation_steps(Pool())]
        else:
            out.append((name, step))
    return out


def start(game):
    global converter
    clear()
    converter = convert.Converter(game, OUT, ROOT + '/tools/release/decode', 'tex3ds', TMP)
    return to_js([name for name, _ in jobs()])


def run_job(number):
    """Runs one step. Returns its line of anim.txt, if any; the files are in OUT."""
    clear()
    line = jobs()[number][1]()
    shutil.rmtree(TMP)
    return line


def finish(lines):
    """All the files are in OUT: adds anim.txt and the manifest, then makes the zip."""
    converter.write_animations(list(lines))
    run(['manifest', OUT], check=True)
    path = ROOT + '/assets.zip'
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for folder, _, files in sorted(os.walk(OUT)):
            for name in sorted(files):
                file = os.path.join(folder, name)
                z.write(file, SD + os.path.relpath(file, OUT))
    return path
