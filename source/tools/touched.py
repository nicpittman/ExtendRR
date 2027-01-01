#!/usr/bin/env python3
"""Which tests a change touches. Part of `make quick` (tools/test.sh), ExtendRR, GPL-3.0-or-later.

  touched.py changed ROOT [BASE]          the changed files, one a line: "+ name" new, "* name" changed, "- name" gone. First line: compared with what
                                          BASE: a folder with the tree from before, or a commit or branch of Git. Without it: Git, from where this
                                          branch began. Exit 3 = there is nothing to compare with
  touched.py tests CHANGED DEPS           the tests of tools/test_host.sh for them: "run NAME why", "all why", "note words"

DEPS is what HOST_DEPS=<file> tools/test_host.sh writes: the compiler's own word for each test. No list by hand decides that a test is NOT run.
In doubt it is "all", with the file that is the reason.
"""
import filecmp, os, re, subprocess, sys

SKIP = {'.git', 'node_modules', '__pycache__'}      # and, by their place, the folders that .gitignore names: local ones and what a build leaves
LOCAL = {'join', 'rig', 'work', 'source/build', 'source/work', 'studio/wasm/build', 'studio/wasm/.build'}


def files(root):
    for folder, dirs, names in os.walk(root):
        dirs[:] = [d for d in dirs if d not in SKIP and os.path.relpath(os.path.join(folder, d), root).replace(os.sep, '/') not in LOCAL]
        for name in names:
            if name != '.DS_Store' and not name.endswith(('.orig', '.rej', '~')):
                yield os.path.relpath(os.path.join(folder, name), root).replace(os.sep, '/')


def by_folder(root, base):
    now, was = set(files(root)), set(files(base))
    same = lambda name: filecmp.cmp(os.path.join(root, name), os.path.join(base, name), shallow=False)
    return [('+', n) for n in now - was] + [('-', n) for n in was - now] + [('*', n) for n in now & was if not same(n)]


def git(root, *args):
    done = subprocess.run(['git', '-C', root, *args], capture_output=True, text=True)
    return done.stdout if done.returncode == 0 else None


def by_git(root, base):
    if os.path.realpath((git(root, 'rev-parse', '--show-toplevel') or '/').strip()) != os.path.realpath(root):
        return None, 'this is no Git repository'
    if not git(root, 'rev-parse', '--verify', '-q', 'HEAD'):
        return None, 'this Git repository has no commit yet'
    if base:
        start = (git(root, 'rev-parse', '--verify', '-q', base + '^{commit}') or '').strip()
        if not start:
            return None, base + ' is no folder and no commit'
    else:                                         # where this branch left the main one; on the main one: the last commit
        start = next((one.strip() for one in (git(root, 'merge-base', 'HEAD', name) for name in ('origin/HEAD', 'origin/main', 'main', 'master')) if one), 'HEAD')
    out = []
    # core.quotePath off and -z: a name with a space or an accent stays one name
    parts = (git(root, 'diff', '--name-status', '--no-renames', '-z', start) or '').split('\0')
    for how, name in zip(parts[::2], parts[1::2]):
        out.append(({'A': '+', 'D': '-'}.get(how[:1], '*'), name))
    out += [('+', name) for name in (git(root, 'ls-files', '--others', '--exclude-standard', '-z') or '').split('\0') if name]
    return out, 'commit ' + (git(root, 'rev-parse', '--short', start) or start).strip()


def changed(root, base=''):
    if base and os.path.isdir(base):
        found, what = by_folder(root, base), 'the folder ' + base
    else:
        found, what = by_git(root, base)
    print(what)
    if found is None:
        return 3
    for how, name in sorted(set(found), key=lambda one: one[1]):
        print(how, name)
    return 0


def tests(changes, deps):
    """changes: [(how, name from the root)]; deps: {'module flac': {files from source/}}"""
    run, every, notes = {}, [], []
    for how, name in changes:
        if not name.startswith('source/'):
            run.setdefault('repo_guide', name + ' changed')      # the map of the repository names files everywhere
            continue
        part = name[len('source/'):]; hit = False
        if part == 'tools/test_host.sh':
            every.append(part + ' runs them all'); continue
        if how == '-':
            every.append(part + ' is gone, and the compiler cannot say who used it'); continue
        for test, made_of in deps.items():
            if part in made_of or any(one.endswith('/') and part.startswith(one) for one in made_of):
                run[test.split()[1] if not test.startswith('arcade ') else 'arcade_' + test.split()[1]] = part; hit = True
            elif '?' in made_of:                  # it reads the tree while it runs, or the compiler could not say
                run.setdefault(test.split()[1] if not test.startswith('arcade ') else 'arcade_' + test.split()[1], 'it may read ' + part)
        if hit:
            continue
        if re.match(r'(src/.*\.(c|h|S)|tests/(harness|fake_)[\w.]*|build\.sh|tests/docker/.*)$', part):
            notes.append(part + ': no test on this computer is made with it. Only the emulator tests run it: sh tools/docker_test.sh modes <modes>, or make player')
        elif not part.endswith('.md') and part not in ('.gitignore', '.gitattributes', 'LICENSE'):
            every.append('nobody says who uses ' + part)
    return run, every, notes


def main(args):
    if args[:1] == ['changed'] and len(args) in (2, 3):
        return changed(*args[1:])
    if args[:1] == ['tests'] and len(args) == 3:
        with open(args[1], encoding='utf-8') as f:
            changes = [(line[0], line[2:].rstrip('\n')) for line in f.readlines()[1:]]
        with open(args[2], encoding='utf-8') as f:
            deps = {line.split(':', 1)[0]: set(line.split(':', 1)[1].split()) for line in f if ':' in line}
        if not deps:
            print('all the list of files of each test is empty'); return 0
        run, every, notes = tests(changes, deps)
        for why in every: print('all', why)
        for name, why in sorted(run.items()): print('run', name, why)
        for words in notes: print('note', words)
        return 0
    print(__doc__, file=sys.stderr); return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
