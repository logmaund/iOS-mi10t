"""Check the retained paired Daybreak click traces and panel captures offline.

Run with the project Python and -B. The viewer and scripted runs are separate.
The viewer proves canvas delivery. Only the scripted run saved both panels.
"""
import hashlib
import json

import daybreak as ui
import phone_pair
from panel_capture import panel_scanlines


POINT = (940, 1800)  # About, in guest coordinates


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def transition(text, start, end):
    frames = list(ui.FRAME.finditer(text))
    i = start[0]
    require([int(m[1]) for m in frames] == list(range(len(frames))), 'frame order')
    require(len(frames) > i+1, 'missing guest response')
    before, after = frames[i:i+2]
    require(tuple(map(int, before.groups())) == start, 'unexpected initial state')
    key = ui.hit(start, *POINT)
    require(key == '4', 'About hit test changed')
    interval = text[before.end():after.start()].splitlines()
    require([line for line in interval if len(line) == 1 and line in ui.KEYS] == [key],
            'missing or unexpected input')
    require(tuple(map(int, after.groups())) == end, 'unexpected guest response')
    return dict(before=before[0].strip(), echo=key, acknowledgement=after[0].strip())


def check_pair(phone, text, first, second):
    result = transition(text, (11, 2, 0, 1, 2, 1, 1), (12, 3, 1, 1, 2, 1, 1))
    require(first != second, 'stale panel')
    require([first, second] == [ui.PANELS[phone.name][i] for i in (11, 12)],
            'unexpected panel content')
    return dict(result, scanlineSHA256=[first, second])


def verify(phone, cpu, log, text, report):
    ui.layout.check(text, ui.MODE, report, True)
    paths = [log.with_suffix(f'.{i}.png') for i in (11, 12)]
    first, second = [hashlib.sha256(panel_scanlines(p.read_bytes(), phone)).hexdigest()
                     for p in paths]
    result = check_pair(phone, text, first, second)
    result['captures'] = list(map(str, paths))
    host_event = f'{log.stem} (11, 2, 0, 1, 2, 1, 1) 4'
    require((ui.WORK/'check.log').read_text().splitlines().count(host_event) == 1,
            'missing scripted host action')
    marker = result['before'] + '\n4\n' + result['acknowledgement']
    require(text.count(marker) == 1, 'ambiguous input interval')
    prefix, _, suffix = text.partition(marker)
    before = prefix + result['before'] + '\n'
    after = result['acknowledgement'] + suffix
    rejected = []
    for reason, trace, panel in (
        ('stale panel', text, first),
        ('missing or unexpected input', before + after, second),
        ('missing guest response', before + '4\n', second),
    ):
        try:
            check_pair(phone, trace, first, panel)
        except ValueError as exc:
            if str(exc) != reason:
                raise
            rejected.append(reason)
        else:
            raise ValueError('accepted negative control ' + reason)

    # Never associate the scripted PNGs with the independent Tk click.
    viewer = ui.WORK/'smoke'/phone.name
    image = ui.WORK/'profiles'/ui.MODE/phone.name/'virtual.efi'
    sha = ui.layout.digest(image)
    require(ui.layout.digest(viewer/'virtual.efi') == sha, 'viewer build mismatch')
    transcript = (viewer/'console.log').read_bytes().decode(errors='replace').replace('\r', '')
    memory = phone_pair.check_profile(transcript, phone)
    click = transition(transcript, (0, 0, 0, 0, 0, 0, 0), (1, 3, 1, 0, 0, 0, 0))
    swap = transcript[transcript.index(click['before']):transcript.index(click['acknowledgement'])]
    require(swap.count('MiniIOMobileFramebuffer: swap 4 layer 0: surface 1 ') == 1 and
            swap.index('\n4\n') < swap.index('MiniIOMobileFramebuffer: swap 4 layer'),
            'missing viewer swap after click')
    require(f'PASS {phone.name} {cpu} viewer {memory} MiB' in
            (ui.WORK/'smoke.log').read_text().splitlines(), 'viewer run incomplete')
    return dict(profile=phone.name, cpu=cpu, efiSHA256=sha, scripted=result,
                viewer=click, rejected=rejected)


if __name__ == '__main__':
    efi, _, reference = ui.inputs()
    rows = phone_pair.reports(efi, ui.WORK, ui.MODE, ['profile-core'],
                              (ui.WORK/'summary.log').read_text().splitlines())
    checks = [verify(phone, cpu, log, text, reference) for phone, cpu, log, text, _ in rows]
    require({r['profile'] for r in checks} == {'apollo', 'bolt'}, 'incomplete pair')
    print(json.dumps(dict(source='retained QEMU runs', guestPoint=POINT,
                          payloadSHA256=ui.layout.digest(efi.parents[3]/'ram.bin'),
                          checks=checks), indent=2))
