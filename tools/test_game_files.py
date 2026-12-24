#!/usr/bin/env python3
"""tools/game_files.py on the folders runtime/tools/game_files_test.cpp leaves: what a game folder without its content gives
the tools equals the full folder.

usage: test_game_files.py WORKDIR WWHD_EXTRACT"""
import hashlib
import os
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_files  # noqa: E402

WORK = None


class GameFiles(unittest.TestCase):
    def setUp(self):
        self.game, self.full = os.path.join(WORK, 'game'), os.path.join(WORK, 'full')
        self.pack = os.path.join('content', 'Common', 'Pack', 'one.pack')

    def whole(self, *path):
        with open(os.path.join(self.full, *path), 'rb') as f:
            return f.read()

    def test_reads_the_image(self):
        self.assertFalse(os.path.exists(os.path.join(self.game, 'content')))
        self.assertEqual(game_files.problem(self.game), '')
        self.assertTrue(game_files.is_file(os.path.join(self.game, self.pack)))
        self.assertEqual(game_files.read(os.path.join(self.game, self.pack)), self.whole(self.pack))
        self.assertFalse(game_files.is_file(os.path.join(self.game, 'content', 'none.bin')))
        with self.assertRaises(OSError):
            game_files.read(os.path.join(self.game, 'content', 'none.bin'))

    def test_names(self):
        folder = os.path.join(self.game, 'content', 'Common')
        self.assertEqual(game_files.names(folder), ['Pack', 'Stage'])
        self.assertEqual([os.path.basename(p) for p in game_files.matching(os.path.join(folder, 'Pack'), '*.pack')], ['one.pack', 'two.pack'])

    def test_hashes_and_a_temporary_folder(self):
        self.assertEqual(game_files.sha256s(self.game, ('.pack', '.szs')), {
            path: hashlib.sha256(self.whole(path)).hexdigest()
            for path in (self.pack, os.path.join('content', 'Common', 'Pack', 'two.pack'), os.path.join('content', 'Common', 'Stage', 'sea_Room1.szs'))})
        with tempfile.TemporaryDirectory() as work:
            with game_files.as_folder(self.game, work, ['*.pack']) as folder:
                with open(os.path.join(folder, self.pack), 'rb') as f:
                    self.assertEqual(f.read(), self.whole(self.pack))
                self.assertFalse(os.path.exists(os.path.join(folder, 'content', 'empty.bin')))
            self.assertEqual(os.listdir(work), [])
        with game_files.as_folder(self.full) as folder:
            self.assertEqual(folder, self.full)

    def test_list_file(self):
        with tempfile.TemporaryDirectory() as game:
            image = os.path.join(game, 'a = b.wux')
            game_files.write_list(game, image, ['keys.txt'])
            named = game_files.read_list(game)
            self.assertEqual((named['image'], named['keys']), (image, [os.path.join(game, 'keys.txt')]))
            self.assertIn('a = b.wux', game_files.problem(game))
            for path in (image, os.path.join(game, 'keys.txt')):
                open(path, 'w').close()
            self.assertEqual(game_files.problem(game), '')


if __name__ == '__main__':
    WORK, os.environ['WWHD_EXTRACT'] = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    unittest.main(argv=sys.argv[:1])
