import tempfile
import unittest
from pathlib import Path
from unittest import mock

import layout_migration
import prepare_switch_release
from prepare_switch_release import TITLE_ID, copy_rom, install


def validate_container_name(path):
    # probe_rom.probe() rejects anything not named .3ds/.cci before reading it.
    if path.suffix.lower() not in ('.3ds', '.cci'):
        raise ValueError('Select a decrypted .3ds or .cci dump')


def staged_tree(root, marker):
    for path in ('load/mods/'+TITLE_ID+'/code.bps', 'setup/original/romfs/layout/Joker.gar',
                 layout_migration.BASELINE, 'setup/ready.json', 'config/mm3d-local/presentation.json'):
        (root/path).parent.mkdir(parents=True, exist_ok=True)
        (root/path).write_text(marker)


class InstallTest(unittest.TestCase):
    def test_fresh_install_moves_everything(self):
        with tempfile.TemporaryDirectory() as tmp:
            staged, target = Path(tmp)/'staged', Path(tmp)/'target'
            staged_tree(staged, 'new')
            self.assertFalse(install(staged, target))
            self.assertEqual((target/'config/mm3d-local/presentation.json').read_text(), 'new')
            self.assertEqual((target/'load/mods'/TITLE_ID/'code.bps').read_text(), 'new')
            self.assertTrue((target/'load/textures'/TITLE_ID).is_dir())

    def test_rerun_replaces_resources_and_keeps_settings_and_saves(self):
        with tempfile.TemporaryDirectory() as tmp:
            staged, target = Path(tmp)/'staged', Path(tmp)/'target'
            staged_tree(target, 'old')
            (target/'load/mods'/TITLE_ID/'stale.bin').write_text('old')
            (target/'sdmc/save.bin').parent.mkdir(parents=True)
            (target/'sdmc/save.bin').write_text('save')
            staged_tree(staged, 'new')
            self.assertTrue(install(staged, target))
            self.assertEqual((target/'config/mm3d-local/presentation.json').read_text(), 'old')
            self.assertEqual((target/'load/mods'/TITLE_ID/'code.bps').read_text(), 'new')
            self.assertFalse((target/'load/mods'/TITLE_ID/'stale.bin').exists())
            self.assertEqual((target/'setup/ready.json').read_text(), 'new')
            self.assertEqual((target/'sdmc/save.bin').read_text(), 'save')


class CopyRomTest(unittest.TestCase):
    def test_copy_validates_and_lands_as_cci(self):
        with tempfile.TemporaryDirectory() as tmp:
            rom, target = Path(tmp)/'game.3ds', Path(tmp)/'target'
            rom.write_bytes(b'rom')
            with mock.patch.object(prepare_switch_release, 'validate', validate_container_name):
                destination = copy_rom(rom, target)
            self.assertEqual(destination, target/'roms/mm3d.cci')
            self.assertEqual(destination.read_bytes(), b'rom')
            self.assertEqual([p.name for p in (target/'roms').iterdir()], ['mm3d.cci'])


if __name__ == '__main__':
    unittest.main()
