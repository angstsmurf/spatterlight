#!/usr/bin/env python3
"""Check that the Xcode project's magnetic target and test/Makefile build
the same sources as are in Generic/ and Glk/.

Every .c file in Generic/ (except Generic/upstream/) and Glk/ must be in
the Sources phase of the magnetic target, and every one in Generic/ must be
in the SRC of test/Makefile; neither may list a file that isn't there.
Every .h file must be in the project. Run by `make check-sources`.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MAGNETIC = os.path.dirname(HERE)
PROJECT = os.path.join(MAGNETIC, '..', '..', 'Spatterlight.xcodeproj',
                       'project.pbxproj')


def project_files(text):
    """The paths of the .c files the magnetic target compiles, and the names
    of all files the project knows."""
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
        compiled.add(os.path.basename(path.group(1).strip('"')))
    known = set(os.path.basename(p.strip('"')) for p in re.findall(
        r'isa = PBXFileReference;[^}]*?path = ("[^"]*"|[^;]*);', text))
    return compiled, known


def makefile_sources():
    text = open(os.path.join(HERE, 'Makefile')).read()
    src = re.search(r'^SRC :=(.*?)(?:\n\n|\n[A-Z])', text, re.S | re.M)
    return set(os.path.basename(p) for p in
               re.findall(r'\$\(GEN\)/([\w.]+\.c)', src.group(1)))


def files(folder, extension):
    return set(name for name in os.listdir(os.path.join(MAGNETIC, folder))
               if name.endswith(extension))


def main():
    compiled, known = project_files(open(PROJECT).read())
    generic = files('Generic', '.c')
    glk = files('Glk', '.c')
    headers = files('Generic', '.h') | files('Glk', '.h')
    problems = []

    def report(names, message):
        for name in sorted(names):
            problems.append('%s: %s' % (name, message))

    report((generic | glk) - compiled,
           'not built by the magnetic target of the Xcode project')
    report(compiled - generic - glk,
           'built by the magnetic target but not in Generic/ or Glk/')
    make = makefile_sources()
    report(generic - make, 'not in SRC of test/Makefile')
    report(make - generic, 'in SRC of test/Makefile but not in Generic/')
    report(headers - known, 'not in the Xcode project')

    for problem in problems:
        print('check_sources: ' + problem)
    if problems:
        return 1
    print('check_sources: %d Generic and %d Glk sources agree'
          % (len(generic), len(glk)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
