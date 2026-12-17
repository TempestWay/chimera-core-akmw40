import json
import os
import subprocess
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

def revision(directory):
    return subprocess.check_output(['git', '-C', directory, 'rev-parse', 'HEAD'], text=True).strip()

commit = revision('.')
version = '0.3.0-' + commit[:8]
buttons = ['P1 Up', 'P1 Down', 'P1 Left', 'P1 Right', 'P1 Button 1', 'P1 Button 2', 'Pause']
controller = 'AKMW40 Controller'
config = dict(
    coreName='AKMW40', kind='game', systemId='AKMW40', systemNames={'AKMW40': 'Alex Kidd in Miracle World - 40 Year Edition'},
    author='mr-finster (AKMW40), TempestWay (Chimera integration)',
    url='https://github.com/TempestWay/chimera-core-akmw40',
    version=version, runsOn=['windows-x86_64','linux-x86_64'],
    romFile='rom', deterministic=False, memoryLayoutMiB=[128,4,8,4,512],
    video=dict(drawEveryFrame=True,width=2048,height=576,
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
                                     formats=['sms'],help='slot.cart.help'),
                                     dict(id='art',title='slot.art',min=1,max=1,formats=['pack'],help='slot.art.help')]},
    'languages/en.json': {'texts':{'setting.renderer':'Renderer',
        'setting.renderer.about':'The 40 Year Edition requires hardware OpenGL. GPU output may vary between drivers.',
        'slot.art':'40 Year art','slot.art.help':'Select alexkidd16.pack from your AKMW40 folder.','slot.cart':'Alex Kidd Rev 1','slot.cart.help':'Raw 128 KiB SMS cartridge without header.'}},
    'default_keybinds.json': {'AllTrollers':{controller:dict(zip(buttons,['Up','Down','Left','Right','Z','X','Enter']))}},
}
texts = files['languages/en.json']['texts']

def setting(name, label, help_text, default, choices=None):
    key = 'setting.' + name
    texts[key] = label
    texts[key + '.about'] = help_text
    entry = dict(name=name, display=key, description=key + '.about', default=default,
                 type='enum' if choices else 'bool')
    if choices:
        assert default in choices
        entry['options'] = list(choices)
        entry['optionLabels'] = {k: key + '.' + k for k in choices}
        for k, title in choices.items():
            texts[entry['optionLabels'][k]] = title
    config['settings'].append(entry)

setting('art', 'Picture / Art', 'Select the tile and sprite artwork.', 'remastered',
        {'remastered':'Remastered (40 Year)', 'original':'Original (8-bit)'})
setting('widescreen', 'Picture / Widescreen', 'Choose the visible play area. Auto uses the 16:9 core canvas.',
        'auto', {'off':'Off (4:3)', 'auto':'Auto (16:9)', '16x10':'16:10',
                 '16x9':'16:9', '21x9':'21:9', '32x9':'32:9'})
setting('shadows', 'Picture / Shadows', 'Draw 3D shadows.', True)
setting('hud', 'Picture / HUD', 'Display lives, money and the Power Bracelet.', True)
setting('deathScreenShake', 'Picture / Death Screen Shake', 'Shake the screen when a life is lost.', True)
setting('food', 'Picture / Food', 'Select the food shown in the game.', 'riceball',
        {'riceball':'Rice Ball', 'hamburger':'Hamburger'})
setting('frameRate', 'Screen / Frame Rate',
        'Original gives one movie frame per game step. Higher rates interpolate additional movie frames. Inputs are read only on game steps.',
        'original', {'original':'60 (Original)', '120':'120 Hz', '144':'144 Hz', '165':'165 Hz', '240':'240 Hz'})
setting('music', 'Sound / Music', 'FM changes the music and keeps PSG sound effects.', 'psg',
        {'psg':'Original (PSG)', 'fm':'FM (YM2413)'})
config['settings'].append(dict(name='renderer', display='setting.renderer', type='enum',
                               options=['opengl-hw'], default='opengl-hw', description='setting.renderer.about'))

with ZipFile('build/akmw40.chimeraCore','w') as archive:
    def add(name, data):
        archive.writestr(ZipInfo(name), data, compress_type=ZIP_DEFLATED)
    for name, data in files.items():
        add(name, json.dumps(data, indent=2))
    add('core.wbx', Path('build/core.wbx').read_bytes())
    add('LICENSES.md', '\n\n'.join(Path(p).read_text() for p in ['upstream/LICENSE','kit/LICENSE','kit/NOTICE']))
