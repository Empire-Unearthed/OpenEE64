"""Run the server's sent-message scans and slot changes without a network or a game."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def extract():
    source = (ROOT / 'src/Low-Level Engine/Network Engine/NEMessageManager.cpp').read_text()
    methods = []
    for name in ('GetSentMessage', 'WhoHasNotResponded', 'WhoHasNotRespondedNext',
                 'RegisterSlot', 'UnregisterSlot'):
        pos = source.index('NEMessageManager::' + name + '(')
        body = source[source.rindex('\n', 0, pos) + 1:source.index('\n}', pos) + 2]
        if name == 'GetSentMessage':
            body = body.replace('{', '{\n    checkSentLock();', 1)
        # Check iterator use even on standard libraries without checked tree iterators.
        body = body.replace('std::map<unsigned char, bool>', 'Responses')
        methods.append(body.replace('std::deque<NEMMXfer*>', 'TransferQueue'))
    return '\n'.join(methods) + '\n'


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        (out / 'response_slots.inc').write_text(extract())
        binary = out / ('slots.exe' if os.name == 'nt' else 'slots')
        subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++17', '-O1', '-I', out,
                        Path(__file__).with_suffix('.cpp'), '-o', binary], check=True)
        subprocess.run([binary], check=True, timeout=10)
