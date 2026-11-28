#!/usr/bin/env python3
"""Stage Dekopon-DekUI game resources for a Nintendo Switch SD card.

Horizon cannot run the desktop setup helper, so run this once on a PC. It builds the same
verified Restoration/HD HUD mod and original layout extracts as the desktop first launch, laid
out as the Dekopon-DekUI user folder. Copy the output's ``switch`` folder to the SD card root.

Existing DekUI settings (config/mm3d-local) are kept; game resources are replaced.
"""
import argparse
import json
from pathlib import Path
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))

from build_release_assets import build, RESOURCES  # noqa: E402
from graphical_setup import select_restoration, stage_restoration  # noqa: E402
from release_setup import write  # noqa: E402
from setup_game_folder import extract, validate  # noqa: E402
from upgrade_game_resources import RESOURCE_VERSION  # noqa: E402
import layout_migration  # noqa: E402

TITLE_ID = '0004000000125500'
SD_DIR = 'dekopon-dekui'


def stage(rom, user, selected):
    """Write the regenerated game resources into an empty ``user`` folder."""
    layout_policy = layout_migration.policy(RESOURCES)
    with tempfile.TemporaryDirectory(prefix='.mm3d-inputs-', dir=user.parent) as tmp:
        restoration = Path(tmp)
        stage_restoration(selected, restoration)
        original = user/'setup/original'
        extract(rom, original)
        build(original, restoration, user/'load/mods'/TITLE_ID)
    write(user, layout_migration.BASELINE, layout_migration.baseline(layout_policy))
    defaults = user/'config/mm3d-local'
    shutil.copytree(RESOURCES/'defaults', defaults)
    notebook = defaults/'notebook.json'
    settings = json.loads(notebook.read_text())
    settings['source_archive'] = 'setup/original/romfs/layout/Joker.Main.Play.SubMenu.gar'
    settings['fade_source'] = 'setup/original/romfs/layout/Joker.gar'
    notebook.write_text(json.dumps(settings, indent=2)+'\n')
    # 60fps CPU interpolation turns off hardware shaders, which the Switch cannot run without.
    presentation = defaults/'presentation.json'
    settings = json.loads(presentation.read_text())
    settings['interpolation_60fps'] = False
    presentation.write_text(json.dumps(settings, indent=2)+'\n')
    rom_sha256 = json.loads((RESOURCES/'supported-rom.json').read_text())['main_partition_sha256']
    (user/'setup/ready.json').write_text(json.dumps({
        'version': 1, 'resource_version': RESOURCE_VERSION,
        'layout_version': layout_migration.VERSION, 'rom_sha256': rom_sha256})+'\n')


def install(staged, target):
    """Move staged resources into ``target`` without touching saves or existing settings."""
    for owned in ('load/mods/'+TITLE_ID, 'setup/original'):
        if (target/owned).exists():
            shutil.rmtree(target/owned)
    for path in ('load/mods/'+TITLE_ID, 'setup/original', layout_migration.BASELINE, 'setup/ready.json'):
        (target/path).parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(staged/path), str(target/path))
    (target/'load/textures'/TITLE_ID).mkdir(parents=True, exist_ok=True)
    if not (target/'config/mm3d-local').exists():
        (target/'config').mkdir(parents=True, exist_ok=True)
        shutil.move(str(staged/'config/mm3d-local'), str(target/'config/mm3d-local'))
        return False
    return True


def copy_rom(rom, target):
    destination = target/'roms/mm3d.cci'
    if destination.exists():
        if destination.stat().st_size == rom.stat().st_size:
            validate(destination)
            return destination
        raise ValueError(f'{destination} already exists and is a different file; remove it first.')
    destination.parent.mkdir(parents=True, exist_ok=True)
    # validate() only accepts .cci/.3ds names.
    partial = destination.with_name('mm3d.partial.cci')
    shutil.copyfile(rom, partial)
    validate(partial)
    partial.rename(destination)
    return destination


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--rom', type=Path, required=True,
                        help='Decrypted Majora\'s Mask 3D (USA, Rev 1) .cci/.3ds')
    parser.add_argument('--output', type=Path, required=True,
                        help='SD card root, or a folder whose contents you will copy to the SD card root')
    for name in ('patch', 'exheader', 'hud'):
        parser.add_argument('--'+name, type=Path, help='Override the bundled Restoration/HUD input')
    parser.add_argument('--skip-rom', action='store_true',
                        help='Do not copy the game to switch/%s/roms/' % SD_DIR)
    args = parser.parse_args()
    try:
        if not args.rom.is_file():
            raise ValueError('Select your decrypted game file (.cci or .3ds).')
        validate(args.rom)
        selected = select_restoration(args.patch, args.exheader, args.hud)
        target = args.output/'switch'/SD_DIR
        target.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='.mm3d-switch-', dir=target) as tmp:
            staged = Path(tmp)/'user'
            staged.mkdir()
            stage(args.rom, staged, selected)
            kept_settings = install(staged, target)
        print('Staged game resources in', target)
        if kept_settings:
            print('Kept existing DekUI settings in', target/'config/mm3d-local')
        if not args.skip_rom:
            print('Copied game to', copy_rom(args.rom, target))
        print('Copy the "switch" folder from', args.output, 'to the root of your SD card.')
    except (ValueError, OSError) as error:
        parser.exit(1, str(error)+'\n')


if __name__ == '__main__':
    main()
