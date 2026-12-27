#!/usr/bin/env python3
"""Make the bundled plugins show translated input names.

usage: patch_plugins.py <plugins folder> <output folder>

Only the places that draw a name are changed; settings files keep the original.
"""
import os
import sys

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
    'commonui/init.lua': [
        ("table.insert(items, { field.name, '', '' })", "table.insert(items, { field.display_name, '', '' })"),
    ],
}


def main(source, target):
    for name, edits in EDITS.items():
        text = open(os.path.join(source, name), encoding='utf-8', newline='').read()
        for old, new in edits:
            if text.count(old) != 1:
                sys.exit('%s: expected once: %s' % (name, old))
            text = text.replace(old, new)
        path = os.path.join(target, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, 'w', encoding='utf-8', newline='').write(text)


if __name__ == '__main__':
    main(*sys.argv[1:])
