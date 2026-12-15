import json
import os
import subprocess
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

def revision(directory):
    return subprocess.check_output(['git', '-C', directory, 'rev-parse', 'HEAD'], text=True).strip()

commit = revision('.')
version = '0.1.0-' + commit[:8]
buttons = ['P1 Up', 'P1 Down', 'P1 Left', 'P1 Right', 'P1 Button 1', 'P1 Button 2', 'Pause']
controller = 'AKMW40 Controller'
config = dict(
    coreName='AKMW40', systemId='SMS', systemNames={'SMS': 'Master System'},
    author='mr-finster (AKMW40), TempestWay (Chimera integration)',
    url='https://github.com/TempestWay/chimera-core-akmw40',
    version=version, runsOn=['windows-x86_64','linux-x86_64'],
    romFile='rom', deterministic=True, memoryLayoutMiB=[32,4,4,4,32],
    video=dict(width=256,height=192,virtualWidth=256,virtualHeight=192,
               vsyncNumerator=3579545,vsyncDenominator=59736,getBgra='GetVideoBgra'),
    audio=dict(samplesPerFrame=2048,channels=2,rate=48000,get='GetAudio'),
    input=dict(name=controller,buttons=buttons,axes=[],
               mnemonics=dict(zip([b.removeprefix('P1 ') for b in buttons], 'UDLR12p'))),
    settings=[], firmware=[])
meta = dict(version=version,source=dict(commit=commit,origin=config['url'],dirty=False),
            guestKit=dict(name='miniBox',commit=revision('kit')),
            upstream=dict(name='AKMW40',pin=revision('upstream')))
files = {
    'waterbox.config': config,
    'build.json': meta,
    'file_slots.json': {'slots':[dict(id='cart',title='slot.cart',min=1,max=1,
                                     formats=['sms'],help='slot.cart.help')]},
    'languages/en.json': {'texts':{'slot.cart':'Cartridge','slot.cart.help':'Raw 128 KiB SMS cartridge without header.'}},
    'default_keybinds.json': {'AllTrollers':{controller:dict(zip(buttons,['Up','Down','Left','Right','Z','X','Enter']))}},
}
with ZipFile('build/akmw40.chimeraCore','w') as archive:
    def add(name, data):
        archive.writestr(ZipInfo(name), data, compress_type=ZIP_DEFLATED)
    for name, data in files.items():
        add(name, json.dumps(data, indent=2))
    add('core.wbx', Path('build/core.wbx').read_bytes())
    add('LICENSES.md', '\n\n'.join(Path(p).read_text() for p in ['upstream/LICENSE','kit/LICENSE','kit/NOTICE']))
