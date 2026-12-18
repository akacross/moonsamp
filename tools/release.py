#!/usr/bin/env python3
"""
Publish a GitHub release of moonsamp from a tag that is already pushed.

    python3 tools/release.py v0.4.9 "moonsamp 0.4.9" notes.md

Runs tools/package.sh <tag>, and creates the GitHub release
github.com/akacross/moonsamp/releases/tag/<tag> with dist/moonsamp.zip
attached, so players download it from
releases/download/<tag>/moonsamp.zip. It then downloads the zip back through
that link and checks it is byte-for-byte the one it built.

Uses the gh CLI (gh auth login). An existing release is left alone, so a
failed run can simply be repeated. (GitLab releases are retired.)
"""
import argparse, hashlib, os, subprocess, sys, time, urllib.request

REPO = 'akacross/moonsamp'
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

p = argparse.ArgumentParser(description='Create a GitHub release from a pushed tag.')
p.add_argument('tag', help='pushed tag, e.g. v0.4.9')
p.add_argument('name', help='release title, e.g. "moonsamp 0.4.9"')
p.add_argument('notes', help='Markdown file with the release description')
a = p.parse_args()


def git(*args):
    return subprocess.run(['git', '-C', ROOT, *args], capture_output=True, text=True,
                          check=True).stdout.strip()


def remote_tag_commit(remote):
    """Commit the tag points at on the remote, or '' if it is not there."""
    out = git('ls-remote', remote, f'refs/tags/{a.tag}^{{}}') or \
          git('ls-remote', remote, f'refs/tags/{a.tag}')
    return out.split()[0] if out else ''


if subprocess.run(['gh', 'release', 'view', a.tag, '-R', REPO],
                  capture_output=True).returncode == 0:
    print(f'release {a.tag} already exists, nothing to do')
    sys.exit(0)

# The release must describe what was pushed, not a local-only or moved tag.
# origin is GitHub; fall back to the github remote for older clone layouts.
remotes = git('remote').split()
remote = 'origin' if 'origin' in remotes and 'github.com' in git('remote', 'get-url', 'origin') \
    else 'github' if 'github' in remotes else None
if remote is None:
    sys.exit('no GitHub remote (origin or github) in this clone')
there = remote_tag_commit(remote)
if not there:
    sys.exit(f'tag {a.tag} is not on {remote} (GitHub); push it first')
if there != git('rev-parse', f'{a.tag}^{{commit}}'):
    sys.exit(f'tag {a.tag} on {remote} points somewhere else than the local tag')

subprocess.run(['bash', os.path.join(ROOT, 'tools', 'package.sh'), a.tag], check=True)
zpath = os.path.join(ROOT, 'dist', 'moonsamp.zip')
zbytes = open(zpath, 'rb').read()
zsha = hashlib.sha256(zbytes).hexdigest()

notes = open(a.notes).read().strip()
notes_path = os.path.join(ROOT, 'dist', '.release-notes.md')
open(notes_path, 'w').write(notes + '\n')
r = subprocess.run(['gh', 'release', 'create', a.tag, zpath, '-R', REPO, '--verify-tag',
                    '--title', a.name, '--notes-file', notes_path],
                   capture_output=True, text=True)
os.remove(notes_path)
if r.returncode != 0:
    sys.exit(f'release failed: {r.stderr.strip()}')
page = r.stdout.strip().splitlines()[-1] if r.stdout.strip() else f'https://github.com/{REPO}/releases/tag/{a.tag}'

link = f'https://github.com/{REPO}/releases/download/{a.tag}/moonsamp.zip'
served = None
for _ in range(6):
    try:
        with urllib.request.urlopen(link) as resp:
            served = resp.read()
        break
    except Exception:
        time.sleep(5)
if served is None:
    sys.exit(f'created {page}, but {link} could not be downloaded to check it')
if hashlib.sha256(served).hexdigest() != zsha:
    sys.exit(f'created {page}, but {link} does not serve the uploaded zip')

print(f'{a.name} released: {page}')
print(f'  download {link}')
print(f'  moonsamp.zip sha256 {zsha} ({len(zbytes)} bytes)')
