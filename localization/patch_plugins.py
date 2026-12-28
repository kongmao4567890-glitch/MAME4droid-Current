#!/usr/bin/env python3
"""Make the bundled plugins show translated input names, and keep the high
scores of patched ROMs apart from the ones of the originals.

usage: patch_plugins.py <plugins folder> <output folder>

Only the places that draw a name are changed; settings files keep the original.
"""
import os
import sys

OPEN_SCORES = """\
\tlocal function open_scores ()
\t\tlocal name = get_file_name();
\t\tlocal old = io.open(name .. ".old", "rb");
\t\tif old then
\t\t\t-- version 1.41.9 put them aside
\t\t\tlocal size = old:seek("end");
\t\t\told:close();
\t\t\tif size > 0 then
\t\t\t\tos.remove(name);
\t\t\t\tos.rename(name .. ".old", name);
\t\t\telse
\t\t\t\tos.remove(name .. ".old");
\t\t\tend
\t\tend
\t\t-- patched ROMs start with the scores of the original
\t\treturn io.open(name, "rb") or io.open(get_data_path() .. '/' .. emu.romname() .. ".hi", "rb");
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
        ('\tlocal function read_scores ( posdata )\n', OPEN_SCORES + '\tlocal function read_scores ( posdata )\n'),
        ('local input = io.open(get_file_name(), "rb");', 'local input = open_scores();'),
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
