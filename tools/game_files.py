"""The installed game's files for the Python tools, wherever they lie.

A path keeps its form, <game>/content/Common/Pack/x.pack. A file that is not there is read inside the player's own disc
image or Cemu archive, which <game>/content.txt names (runtime/src/game_files.cpp has the format), by tools/bin's
wwhd-extract (WWHD_EXTRACT names another). Names inside the image match without case, as on the Wii U.
"""
import contextlib
import fnmatch
import functools
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile

LIST = 'content.txt'
CONTENT = 'content'


class GameFilesError(OSError):
    pass


def read_list(game):
    """content.txt as {'image': path, 'keys': [path, ...], 'title': folder}; None when the game folder has none"""
    try:
        with open(os.path.join(game, LIST), encoding='utf-8') as f:
            lines = f.read().splitlines()
    except FileNotFoundError:
        return None
    named = {'image': '', 'keys': [], 'title': ''}
    for line in lines:
        name, _, value = line.partition('=')
        if name == 'keys':
            named['keys'].append(os.path.join(game, value))  # a bare name lies in the game folder
        elif name in named:
            named[name] = value
    return named


def write_list(game, image, keys=(), title=None):
    """game/content.txt: the files the game is read from, by path (a key file's bare name: in the game folder). The keys
    themselves are never in it."""
    lines = ['image=' + os.path.abspath(image)] + \
            ['keys=' + (os.path.abspath(k) if os.path.dirname(k) else k) for k in keys] + (['title=' + title] if title else [])
    if any('\n' in line or '\r' in line for line in lines):
        raise GameFilesError('a file name with a line break in it cannot be used: %r' % image)
    with open(os.path.join(game, LIST), 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')


def problem(game):
    """'' when content.txt names files that are there (or there is none), else what is missing, for the player"""
    named = read_list(game)
    if named is None:
        return ''
    if not os.path.isfile(named['image']):
        return "The game's disc image is not there: %s" % named['image']
    missing = [k for k in named['keys'] if not os.path.isfile(k)]
    return 'The key file is not there: %s' % missing[0] if missing else ''


def extractor():
    here = os.path.dirname(os.path.abspath(__file__))
    name = 'wwhd-extract' + ('.exe' if sys.platform == 'win32' else '')
    for path in (os.environ.get('WWHD_EXTRACT'), os.path.join(here, 'bin', name), os.path.join(here, '..', 'build', 'agent', name)):
        if path and os.path.isfile(path):
            return path
    raise GameFilesError('wwhd-extract is missing: the game files in the disc image cannot be read')


def run_extractor(game, command, *arguments, options=()):
    named = read_list(game)
    cmd = [extractor()] + list(options)
    for key in named['keys']:
        cmd += ['--keys-txt', key]
    if named['title']:
        cmd += ['--title', named['title']]
    p = subprocess.run(cmd + [command, named['image'], *arguments], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode:
        raise GameFilesError(p.stderr.decode('utf-8', 'replace').strip() or 'wwhd-extract stopped with %d' % p.returncode)
    return p.stdout


@functools.lru_cache(maxsize=4)
def image_files(game):
    """lower-case path -> (path as on the disc, size) of the content files inside the image; {} without one"""
    named = read_list(game)
    if named is None:
        return {}
    files = {}
    for line in run_extractor(game, 'list').decode('utf-8').splitlines():
        size, _, path = line.strip().partition('  ')
        if named['title']:  # an archive lists every title's files
            title, _, path = path.partition('/')
            if title.lower() != named['title'].lower():
                continue
        if path.lower().startswith(CONTENT + '/'):
            files[path.lower()] = (path, int(size))
    return files


def sha256s(game, suffixes):
    """relative path -> SHA-256 of the files inside the image whose name ends so; {} without one"""
    files = [f for f in image_files(game).values() if f[0].lower().endswith(tuple(suffixes))]
    out = {}
    for at in range(0, len(files), 100):  # a command line has a length limit
        some = files[at:at + 100]
        data = memoryview(run_extractor(game, 'cat', *(path for path, _ in some)))
        for path, size in some:
            out[os.path.join(*path.split('/'))] = hashlib.sha256(data[:size]).hexdigest()
            data = data[size:]
    return out


def _locate(path):
    """(game folder, path inside the image) of a path below <game>/content, else (None, None)"""
    parts = os.path.normpath(str(path)).split(os.sep)
    for i in range(len(parts) - 1, -1, -1):
        if parts[i].lower() == CONTENT:
            game = os.sep.join(parts[:i]) or (os.sep if os.path.isabs(str(path)) else '.')
            if os.path.isfile(os.path.join(game, LIST)):
                return game, '/'.join(parts[i:])
    return None, None


def _in_image(path):
    if os.path.exists(path):
        return None, None
    game, inside = _locate(path)
    found = image_files(game).get(inside.lower()) if game else None
    return (game, found) if found else (None, None)


def is_file(path):
    return os.path.isfile(path) or _in_image(path)[1] is not None


def read(path):
    game, found = _in_image(path)
    if found is None:
        with open(path, 'rb') as f:
            return f.read()
    return run_extractor(game, 'cat', found[0])


def names(folder):
    """the names of the files and folders in a folder, sorted"""
    out = {n.lower(): n for n in (os.listdir(folder) if os.path.isdir(folder) else [])}
    game, inside = _locate(folder)
    if game:
        start = inside.lower() + '/'
        for low, (path, _) in image_files(game).items():
            if low.startswith(start):
                name = path[len(start):].split('/')[0]
                out.setdefault(name.lower(), name)
    return sorted(out.values())


def matching(folder, pattern):
    """the paths in a folder whose name matches a pattern, sorted"""
    return [os.path.join(folder, n) for n in names(folder) if fnmatch.fnmatchcase(n, pattern)]


@contextlib.contextmanager
def as_folder(game, work=None, only=()):
    """A game folder with its content files in it, for tools that need real files: the folder itself, or a temporary one
    (below work) written from the image and removed afterwards. only: patterns of the paths that are needed (default: all)."""
    if read_list(game) is None:
        yield game
        return
    tmp = tempfile.mkdtemp(prefix='game-', dir=work)
    try:
        run_extractor(game, 'extract', tmp, options=['--progress'] + [o for pattern in only for o in ('--only', pattern)])
        for folder, _, files in os.walk(os.path.join(game, CONTENT)):  # what lies in the folder comes before the image
            to = os.path.join(tmp, CONTENT, os.path.relpath(folder, os.path.join(game, CONTENT)))
            os.makedirs(to, exist_ok=True)
            for name in files:
                shutil.copyfile(os.path.join(folder, name), os.path.join(to, name))
        yield tmp
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
