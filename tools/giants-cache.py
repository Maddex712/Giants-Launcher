"""Verify or selectively repair the owner's optional Giants gallery, offline."""
import argparse, hashlib, pathlib, re, subprocess
P=pathlib.Path
root='/sdcard/Arkeyan/Giants/launcher-cache'
def read_manifest(f):
    result={}
    for line in f.splitlines():
        digest, path=line.split('  ',1)
        path=path.removeprefix('./')
        if not re.fullmatch('[0-9a-f]{64}',digest) or not re.fullmatch(r'[a-zA-Z0-9_ /.-]+',path) or '..' in path or path.startswith('/'):
            raise ValueError('Unsafe path or digest')
        result[path]=digest
    if not result: raise ValueError('Empty manifest')
    return result
def sha(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
    return h.hexdigest()
def run(*args):
    return subprocess.check_output(['adb',*args],text=True).strip()
def idle():
    if run('shell','pidof dev.maddex.giants dev.maddex.giants:game || true'):
        raise SystemExit('Close the launcher and game before repairing.')
def check(folder,manifest,repair=False,local_only=False):
    expected=read_manifest(manifest.read_text())
    for file,digest in expected.items():
        if sha(folder/file)!=digest:raise SystemExit('Local mismatch '+file)
    print('Verified local files',len(expected))
    if local_only:return
    listing=run('shell',f'if test -d {root}; then cd {root} && find . -type f -exec sha256sum {{}} \\;; fi')
    actual=read_manifest(listing) if listing else {}
    different=[k for k,v in expected.items() if actual.get(k)!=v]
    print('Missing or changed',len(different),'  Additional files left alone',len(actual.keys()-expected.keys()))
    for name in different:print(name)
    if not repair and different:raise SystemExit(1)
    if different:
        idle()
        safe=run('shell','mktemp -d /sdcard/Arkeyan/Giants/gallery-backup.XXXXXX')
        if not re.fullmatch('/sdcard/Arkeyan/Giants/gallery-backup[.][a-zA-Z0-9]{6}',safe):raise ValueError(safe)
        for name in different:
            dest=root+'/'+name.replace(' ',chr(92)+' ')
            parent=str(P(name).parent)
            run('shell',f'mkdir -p {root}/"{parent}" {safe}/"{parent}"')
            run('push',str(folder/name),safe+'/staged')
            if run('shell','sha256sum '+safe+'/staged').split()[0]!=expected[name]:raise ValueError(name)
            idle()
            run('shell',f'if test -e {dest}; then cp {dest} {safe}/"{name}" || exit 1; fi; mv {safe}/staged {dest}')
        print('Previous files retained at',safe)
        check(folder,manifest)
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',type=P)
    cli.add_argument('manifest',type=P)
    cli.add_argument('--repair',action='store_true')
    cli.add_argument('--local-only',action='store_true')
    check(**vars(cli.parse_args()))
