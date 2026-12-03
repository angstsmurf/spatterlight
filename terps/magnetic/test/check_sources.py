#!/usr/bin/env python3
"""Check that the Xcode project's magnetic target and test/Makefile build
the same sources as are in emu/, loaders/ and Glk/.

Every .c file in emu/, loaders/ and Glk/, and the files shared from
terps/common_utils, must be in the Sources phase of the magnetic target,
and all but those of Glk/ in the SRC of test/Makefile; neither may list a
file that isn't there. Every .h file
must be in the project. Files are compared by their path from
terps/magnetic, so a file the project finds in the wrong folder counts as
missing. Run by `make check-sources`.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MAGNETIC = os.path.dirname(HERE)
PROJECT = os.path.join(MAGNETIC, '..', '..', 'Spatterlight.xcodeproj',
                       'project.pbxproj')


FOLDERS = ('emu', 'loaders', 'Glk')
# The files of terps/common_utils the interpreter builds. The project knows
# them by their names alone.
SHARED = ('dsk_image.c',)


def magnetic_path(path):
    """A project file reference's path, from terps/magnetic. References in
    the magnetic group are relative to it; the others start at the project
    root."""
    path = path.strip('"')
    prefix = 'terps/magnetic/'
    return path[len(prefix):] if path.startswith(prefix) else path


def project_files(text):
    """The paths of the .c files the magnetic target compiles, and of all
    files the project knows."""
    target = re.search(r'\w+ /\* magnetic \*/ = \{\s*isa = PBXNativeTarget;'
                       r'.*?buildPhases = \((.*?)\);', text, re.S)
    if not target:
        sys.exit('check_sources: no magnetic target in the project')
    sources = None
    for phase in re.findall(r'(\w+) /\* Sources \*/', target.group(1)):
        found = re.search(phase + r' /\* Sources \*/ = \{\s*isa = '
                          r'PBXSourcesBuildPhase;.*?files = \((.*?)\);',
                          text, re.S)
        if found:
            sources = found.group(1)
    if sources is None:
        sys.exit('check_sources: no Sources phase for the magnetic target')
    compiled = set()
    for build_file in re.findall(r'(\w+) /\*', sources):
        ref = re.search(build_file + r' /\* .*? \*/ = \{isa = PBXBuildFile; '
                        r'fileRef = (\w+)', text)
        if not ref:
            sys.exit('check_sources: no build file ' + build_file)
        path = re.search(ref.group(1) + r' /\* .*? \*/ = \{isa = '
                         r'PBXFileReference;[^}]*?path = ("[^"]*"|[^;]*);',
                         text)
        if not path:
            sys.exit('check_sources: no file reference ' + ref.group(1))
        compiled.add(magnetic_path(path.group(1)))
    known = set(magnetic_path(p) for p in re.findall(
        r'isa = PBXFileReference;[^}]*?path = ("[^"]*"|[^;]*);', text))
    return compiled, known


def makefile_sources():
    text = open(os.path.join(HERE, 'Makefile')).read()
    src = re.search(r'^SRC :=(.*?)(?:\n\n|\n[A-Z])', text, re.S | re.M)
    folders = {'EMU': 'emu/', 'LDR': 'loaders/', 'COMMON': ''}
    return set(folders[var] + name for var, name in
               re.findall(r'\$\((\w+)\)/([\w.]+\.c)', src.group(1)))


def files(folders, extension):
    return set(folder + '/' + name for folder in folders
               for name in os.listdir(os.path.join(MAGNETIC, folder))
               if name.endswith(extension))


def main():
    compiled, known = project_files(open(PROJECT).read())
    interp = files(('emu', 'loaders'), '.c')
    glk = files(('Glk',), '.c')
    headers = files(FOLDERS, '.h')
    problems = []

    def report(names, message):
        for name in sorted(names):
            problems.append('%s: %s' % (name, message))

    shared = set(SHARED)
    report((interp | glk | shared) - compiled,
           'not built by the magnetic target of the Xcode project')
    report(compiled - interp - glk - shared,
           'built by the magnetic target but not in emu/, loaders/ or Glk/')
    make = makefile_sources()
    report((interp | shared) - make, 'not in SRC of test/Makefile')
    report(make - interp - shared,
           'in SRC of test/Makefile but not in emu/ or loaders/')
    report(headers - known, 'not in the Xcode project')

    for problem in problems:
        print('check_sources: ' + problem)
    if problems:
        return 1
    print('check_sources: %d emu and loaders and %d Glk sources agree'
          % (len(interp), len(glk)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
