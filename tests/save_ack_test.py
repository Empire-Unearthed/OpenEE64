"""Exercise real save dispatch, completion, throttle and matching with no game or sockets."""
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def method(text, name):
    pos = text.index(name + '(')
    return text[text.rindex('\n', 0, pos)+1:text.index('\n}', pos)+2] + '\n'


def prepare(out):
    net = ROOT / 'src/Low-Level Engine/Network Engine'
    game = ROOT / 'src/Empire Earth'
    client = (net / 'NESynchronousClient.cpp').read_text()
    header = (ROOT / 'include/lle/NESynchronousClient.h').read_text()
    ee = (game / 'Communications/EEClient.cpp').read_text()
    messages = (game / 'Communications/EEMessage.cpp').read_text()
    mh = (ROOT / 'include/ee/EEMessage.h').read_text()
    physics = (game / 'Physics Thread/EEPhysics.cpp').read_text()
    playback = (net / 'NERecordPlayback.cpp').read_text()
    manager = (net / 'NEMessageManager.cpp').read_text()
    # Retain initializer lists, omitting OS, thread and UI creation.
    ctors = re.findall(r'^NESynchronousClient::NESynchronousClient\([^)]*\)[^{]*', client, re.M)
    ctors += re.findall(r'^EEClient::EEClient\(\)[^{]*', ee, re.M)
    (out / 'constructors.inc').write_text(''.join(c + '{}\n' for c in ctors))
    decl = re.findall(r'^\s*(?:explicit NESynchronousClient\(int [^)]*\);|const int m\w+;)', header, re.M)
    (out / 'config.inc').write_text('\n'.join(decl))
    ack = mh.split('class EEMLoadOrSaveGameResponse :', 1)[1].split('\n};', 1)[0]
    (out / 'paused.inc').write_text(next(l for l in ack.splitlines() if 'GetCanSendWhilePaused' in l))
    # Take only the branches visited by normal, live save requests.
    passing = method(playback, 'NERecordPlayback::Process').split('case kRecordModePassing:')[1].split('break;')[0]
    dispatch = method(client, 'NESynchronousClient::ProcessMessage').split('default:')[1].split('break;')[0]
    execute = method(ee, 'EEClient::HandleMessage').split('case kMessageLoadOrSaveGame:')[1].split('break;')[0]
    (out / 'receive.inc').write_text(
        'void Recorder::Process(NEMessage* inMessage) {' + passing + '}\n'
        'void NESynchronousClient::ProcessMessage(NEMessage* inMessage) {' + dispatch + '}\n'
        'void NESynchronousClient::HandleMessage(NEMessage* inMessage) { switch(inMessage->GetType()) {'
        'case kMessageLoadOrSaveGame:' + execute + 'break; default: assert(false); }}\n')
    (out / 'methods.inc').write_text(''.join(method(client, 'NESynchronousClient::' + name)
        for name in ('ProcessUserInputMessage', 'ProcessLocalUserInput', 'RecordPlaybackCallback', 'LagReceiveLossCallback'))
        + method(messages, 'EEMLoadOrSaveGameResponse::EEMLoadOrSaveGameResponse')
        + method(messages, 'EEMLoadOrSaveGame::LoadOrSave')
        + method(messages, 'EEMLoadOrSaveGame::IsResponse')
        + method(physics, 'EEPhysics::ServeLoadSaveRequests')
        + method(manager, 'NEMessageManager::LogResponse'))


def check_wiring(out):
    ctors = (out / 'constructors.inc').read_text()
    if not re.search(r'EEClient::EEClient\(\)\s*:\s*NESynchronousClient\(\s*kMessageLoadOrSaveGameResponse\s*\)', ctors):
        raise AssertionError('EEClient must select the save response type')
    if not re.search(r'NESynchronousClient::NESynchronousClient\(\)\s*:\s*NESynchronousClient\(\s*-1\s*\)', ctors):
        raise AssertionError('The generic client must not exempt any message type')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        prepare(out)
        binary = out / ('ack.exe' if os.name == 'nt' else 'ack')
        subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++17', '-O1', '-I', ROOT / 'include',
                        '-I', out, Path(__file__).with_suffix('.cpp'), '-o', binary], check=True)
        subprocess.run([binary], check=True, timeout=10)
        check_wiring(out)
