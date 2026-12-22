"""RecompLauncher's side of the setup: its environment, and the setup step it runs without a window.

The step is `setup.py --prepare [--copy=PATH] [--disc-key=FILE] [--common-key=FILE]`. It prints `progress 0.4 text`
lines and, for a refused file, `wrong-input ID reason` (recomplauncher.json names the inputs).
"""
import os

PREFIX = "RECOMPLAUNCHER"

# where each setup step starts on the launcher's one bar (setup.py STEP_TITLES)
STEP_STARTS = {"keys": 0.0, "archive": 0.0, "folder": 0.0, "compiler": 0.02, "extract": 0.10, "copy": 0.10,
               "translate": 0.30, "compile": 0.40, "transfer": 0.85, "app": 0.88, "shaders": 0.92, "decomp": 0.94}
# in these the player's copy is what fails, not the build
COPY_STEPS = ("keys", "archive", "folder", "extract", "copy")
COPY_INPUT = "game"
DISC_KEY_INPUT = "disc-key"


def take_environment(environ=None):
    """The launcher's variables, taken out of the environment: the programs setup starts do not get them."""
    environ = os.environ if environ is None else environ
    return {name: environ.pop(name) for name in list(environ) if name.startswith(PREFIX)}


class StepOutput:
    """setup.py's events (Protocol.emit) as the lines the launcher reads."""

    def __init__(self, write=None):
        self.write = write or (lambda line: print(line, flush=True))
        self.step = ""
        self.start = self.end = 0.0
        self.title = ""
        self.shown = None
        self.reached = 0.0

    def progress(self, fraction, text):
        self.reached = fraction = max(self.reached, fraction)  # (a step with several parts starts its count again)
        line = "progress %.2f %s" % (fraction, text)
        if line != self.shown:
            self.shown = line
            self.write(line)

    def emit(self, event):
        kind = event.get("event")
        if kind == "step":
            self.step, self.title = event["id"], event["title"]
            self.start = STEP_STARTS.get(self.step, self.end)
            self.end = min([s for s in STEP_STARTS.values() if s > self.start] or [1.0])
            self.progress(self.start, self.title)
        elif kind == "progress":
            part = event["done"] / event["total"] if event["total"] else 1.0
            self.progress(self.start + (self.end - self.start) * min(max(part, 0.0), 1.0), self.title)
        elif kind == "log" and event["text"].strip():
            self.write(event["text"])


def copy_identity(path):
    """What tells one picked copy from another: its name, size and time (a folder's: its cking.rpx)."""
    if not path:
        return None
    path = os.path.abspath(path)
    named = path
    if os.path.isdir(path):
        named = os.path.join(path, "code", "cking.rpx")
    try:
        st = os.stat(named)
    except OSError:
        return None
    return [os.path.basename(path), st.st_size, int(st.st_mtime)]


class WrongInput(Exception):
    """A picked file the setup refuses: its input's id and the reason."""

    def __init__(self, name, reason):
        super().__init__(reason)
        self.name = name


def picked_source(setup, args):
    """(source, keys, info) for install(), from the files the player picked."""
    path = os.path.abspath(args.copy)
    if os.path.isdir(path) or os.path.basename(path).lower() == "cking.rpx":
        folder = setup.selected_game_folder(path)
        if not folder:
            raise WrongInput(COPY_INPUT, setup.not_a_game_folder(path))
        return ("folder", folder), None, None
    if not os.path.isfile(path):
        raise WrongInput(COPY_INPUT, "The file is not there any more. Choose it again.")
    if path.lower().endswith(".wua"):
        return ("archive", path), None, None
    if not path.lower().endswith((".wux", ".wud")):
        raise WrongInput(COPY_INPUT, "Choose a .wua archive, a .wux or .wud disc image, or an extracted game folder.")
    keys, info, why, _ = setup.resolve_disc_keys(path, {"disc_key_file": args.disc_key, "common_key_file": args.common_key})
    if why:
        problem, message = why
        if problem.startswith("disc_key"):
            raise WrongInput(DISC_KEY_INPUT, message)
        if problem.startswith("common_key"):
            raise setup.SetupError(message)
        raise WrongInput(COPY_INPUT, message)
    return ("image", path), keys, info


def prepare(setup, args, output):
    """The whole step; returns its exit code."""
    try:
        ctx = setup.Ctx(args)
        state = ctx.state()
        picked = copy_identity(args.copy)
        same_copy = not args.copy or picked == state.get("picked_copy")
        if ctx.installed() and same_copy and state.get("version") == ctx.version:
            output.write("progress 1 Already built")
            return 0
        keys = info = None
        if same_copy and setup.valid_game_folder(ctx.game_dir):
            source = ("installed", ctx.game_dir)
            picked = picked or state.get("picked_copy")
        elif args.copy:
            source, keys, info = picked_source(setup, args)
        else:
            raise setup.SetupError("The game files are not here any more. Choose your copy of the game again.")
        new_state = setup.install(ctx, source, keys, info)
        new_state["picked_copy"] = picked
        setup.write_state(ctx.data_dir, new_state)
        if not setup.have_save(ctx.data_dir) and any(setup.import_sources()):
            setup.import_existing(ctx.data_dir)  # copied from an installation outside the launcher, which keeps its own
        output.write("progress 1 Ready to play")
        return 0
    except WrongInput as e:
        output.write("wrong-input %s %s" % (e.name, one_line(e)))
    except setup.NoSpace as e:
        output.write(one_line(e))
    except setup.SetupError as e:
        if output.step in COPY_STEPS and args.copy:
            output.write("wrong-input %s %s" % (COPY_INPUT, one_line(e)))
        else:
            output.write(one_line(e))
    return 1


def one_line(error):
    text = " ".join(str(error).split())
    return text[:1].upper() + text[1:]
