"""Keep the Test 10 RAM disk limited to a label verified against Apple's manifest."""
import hashlib, plistlib
from pathlib import Path

def label(folder):
    raw=(Path(folder)/'BuildManifest.plist').read_bytes()
    if hashlib.sha256(raw).hexdigest()!='f929ea00c7846fa2960d9b8bceeafcc0a93572daf3b595b1ce3cc9f481d3734f':
        raise ValueError('Unexpected restore manifest')
    m=plistlib.loads(raw)
    model='iPhone13,1'
    if model not in m['SupportedProductTypes'] or not any(
        x['Info']['DeviceClass'].lower()=='d52gap' for x in m['BuildIdentities']):
        raise ValueError('Wrong device')
    return ' '.join([model,m['ProductVersion'],m['ProductBuildVersion']])
