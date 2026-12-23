#!/usr/bin/env python3
"""Record a code-free shader template on this computer, without playing (Vulkan).

usage: record_template.py OUT --game GAME_DIR --wwhd BUILT_WWHD --work DIR [--from TEMPLATE_OR_RECORDING ...]

1. the setup's model sweep (tools/installer/model_sweep.py), hidden and muted: every model, stage and placed actor;
2. each shader state and pipeline it makes goes to DIR/recording.bin (WWHD_VK_RECIPE_RECORD);
3. OUT: the states and pipelines without the game's code, checked by the release guard. --from adds code-free
   templates and recordings of play.

A stopped sweep continues at the next start with the same DIR. DIR holds game-derived files: it stays on this
computer. Record again after any change of the shader translation. About 15 minutes and 2 GB of memory.
"""
import argparse
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent / 'installer')]
import model_sweep  # noqa: E402
import shader_prebuild  # noqa: E402
import shaderprep  # noqa: E402


def sweep(wwhd, game, work, recording):
    environment = shader_prebuild.cache_environment(work / 'generation', game, 'vulkan')
    environment['WWHD_VK_RECIPE_RECORD'] = str(recording)
    identity = {'game': str(game), 'runtime': shader_prebuild.file_hash(wwhd)}
    last = [-1]

    def line(text):
        progress = shader_prebuild.parse_progress(text)
        if not progress:
            log.write(text + '\n')
        elif progress[1] and progress[0] * 20 // progress[1] != last[0]:
            last[0] = progress[0] * 20 // progress[1]
            print('%d of %d: %s' % progress, flush=True)

    with (work / 'sweep.log').open('a', encoding='utf-8') as log:
        return model_sweep.run(wwhd, game, work, 'vulkan', identity, environment, line=line,
                               log=lambda text: print(text, flush=True))


def is_template(path):
    try:
        shaderprep.read_template(str(path))
        return True
    except (ValueError, OSError):
        return False


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('out', type=Path)
    parser.add_argument('--game', type=Path, required=True)
    parser.add_argument('--wwhd', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--from', dest='sources', type=Path, nargs='*', default=[])
    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    recording = work / 'recording.bin'
    result = sweep(args.wwhd.resolve(), args.game.resolve(), work, recording)
    if result != 'done':
        sys.exit('the model sweep did not finish (%s): see %s' % (result, work / 'sweep.log'))
    builder = shaderprep.TemplateBuilder()
    for source in [recording, *args.sources]:
        (builder.add_template if is_template(source) else builder.add_cache)(str(source))
        print('%s: now %d states, %d pipelines' % (source.name, len(builder.states), len(builder.pipelines)))
    for warning in builder.report.warnings():
        print('warning: ' + warning)
    data = shaderprep.write_template(builder.document(), args.out, guarded=True)
    print('%s: %d bytes' % (args.out, len(data)))


if __name__ == '__main__':
    main()
