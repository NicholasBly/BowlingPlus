#!/usr/bin/env python3
"""Prints the declarations (fields with offsets, methods with RVAs) of the game's classes whose name matches a regular
expression, from Il2CppDumper's dump.cs: the first look at an unknown part of the game.

  python3 tools/dev/dump_classes.py dump.cs 'Camera|Drag' [max lines per class]

Run by the iOS build's "game report" step with its DUMP_CLASSES pattern."""
import re, sys


def main():
    path, pattern = sys.argv[1], re.compile(sys.argv[2])
    per = int(sys.argv[3]) if len(sys.argv) > 3 else 160
    head = re.compile(r'^(?:\[.*\]\s*)?(?:(?:public|internal|private|protected|sealed|abstract|static)\s+)*'
                      r'(class|struct|enum|interface) (\S+)')
    block, keep, ns, shown = [], False, '', 0
    for line in open(path, encoding='utf-8', errors='replace'):
        if line.startswith('// Namespace:'):
            ns = line.strip()
            continue
        m = head.match(line)
        if m:
            if keep and block:
                print('\n'.join(block[:per]) + ('\n\t... (%d more lines)' % (len(block) - per) if len(block) > per else ''))
                print()
                shown += 1
            name = m.group(2)
            keep = bool(pattern.search(name)) and not name.startswith('<')
            block = [ns, line.rstrip()] if keep else []
            continue
        if keep:
            s = line.rstrip()
            if s.strip() and not s.strip().startswith('[') and 'Attribute' not in s:
                block.append(s.replace('\t', '  '))
    if keep and block:
        print('\n'.join(block[:per]))
        shown += 1
    print(f'({shown} classes matched {pattern.pattern})')


if __name__ == '__main__':
    main()
