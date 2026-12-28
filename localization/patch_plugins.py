#!/usr/bin/env python3
"""Make the bundled plugins show translated input names, and keep the high
scores of patched ROMs apart from the ones of the originals.

usage: patch_plugins.py <plugins folder> <output folder>

Only the places that draw a name are changed; settings files keep the original.
"""
import os
import sys

SET_ASIDE = """\
\tlocal function set_aside ()
\t\tif emu.saves_known() then
\t\t\treturn;
\t\tend
\t\tlocal name = get_file_name() .. ".old";
\t\tlocal file = io.open(name, "rb");
\t\tif not file and not os.rename(get_file_name(), name) then
\t\t\tfile = io.open(name, "wb");
\t\tend
\t\tif file then
\t\t\tfile:close();
\t\tend
\tend


"""

EDITS = {
    'autofire/autofire_menu.lua': [
        ("'%s [%g Hz]'), button.button.name, rate)", "'%s [%g Hz]'), button.button.display_name, rate)"),
        ('button_name = current_button.button.name', 'button_name = current_button.button.display_name'),
    ],
    'inputmacro/inputmacro_menu.lua': [
        ('inputname = input.field.name', 'inputname = input.field.display_name'),
    ],
    'offscreenreload/offscreenreload_menu.lua': [
        ('return input.field.name', 'return input.field.display_name'),
    ],
    'hiscore/init.lua': [
        ("r = get_data_path() .. '/' .. emu.romname() .. \"_\" .. soft .. \".hi\";", "r = get_data_path() .. '/' .. emu.saves_name() .. \"_\" .. soft .. \".hi\";"),
        ("r = get_data_path() .. '/' .. emu.romname() .. \".hi\";", "r = get_data_path() .. '/' .. emu.saves_name() .. \".hi\";"),
        # they may be from patched ROMs, or incomplete
        ('\tlocal function read_scores ( posdata )\n', SET_ASIDE + '\tlocal function read_scores ( posdata )\n\t\tset_aside();\n'),
        ('local str = input:read(row["size"]);', 'local str = input:read(row["size"]);\n\t\t\t\tif not str or #str < row["size"] then\n\t\t\t\t\tbreak;\n\t\t\t\tend'),
    ],
    'commonui/init.lua': [
        ("table.insert(items, { field.name, '', '' })", "table.insert(items, { field.display_name, '', '' })"),
    ],
}


def main(source, target):
    for name, edits in EDITS.items():
        text = open(os.path.join(source, name), encoding='utf-8', newline='').read()
        for old, new in edits:
            if '\r\n' in text:
                old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
            if text.count(old) != 1:
                sys.exit('%s: expected once: %s' % (name, old))
            text = text.replace(old, new)
        path = os.path.join(target, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, 'w', encoding='utf-8', newline='').write(text)


if __name__ == '__main__':
    main(*sys.argv[1:])
