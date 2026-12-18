"""Check server versions and the client from the later counter update. Read only."""
from pathlib import Path
from hashlib import sha256
import json

here=Path(__file__).resolve().parent
root=here.parents[1]
classic=json.loads((here.parent/'classic-rewards/hashes.json').read_text())
timer=json.loads((here.parent/'timer-save/hashes.json').read_text())
counter=json.loads((here.parent/'tier3-counter/hashes.json').read_text())
def verify(file,expected):
    if sha256((root/file).read_bytes()).hexdigest()!=expected:
        raise RuntimeError(f'Unexpected build of {file}')
    print('Verified',file)

for kind in ('login','game'):
    folder=Path('Server-Files')/(kind+'-server')
    verify(folder/'server.dll',timer[kind])
    verify(folder/'ClassicServer.dll','6c3e5b16a92e33a01366736e38d6bb14b4974e7f60c8434fbf3075b0bdb2eb77')
verify('Client/Game.exe',classic['exe'])
verify('Client/game.dll',counter['client'])
verify('Client/ClassicClient.dll',counter['clientExt'])
