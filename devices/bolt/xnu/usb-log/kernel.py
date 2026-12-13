"""Build the instrumented single-CPU kernel in a private copy of the assembled tree."""
import hashlib, os, shutil, subprocess, sys
from pathlib import Path

lab = Path(sys.argv[1]).resolve()
timer = sys.argv[2:] == ['--bolt-timer']
out = lab / ('usb-log06' if timer else 'usb-log04')
out.mkdir(exist_ok=True)
tree = out / 'xnu'
deps = out / 'xnu-deps'
deps.mkdir(exist_ok=True)
hak = lab / 'hakios'
if not tree.exists():
    shutil.copytree(lab / 'xnu-12377-hakios', tree, symlinks=True,
                    ignore=shutil.ignore_patterns('BUILD', '.git'))

def edit(name, digest, changes):
    f = tree / name
    original = (lab / 'xnu-12377-hakios' / name).read_bytes()
    if hashlib.sha256(original).hexdigest() != digest or f.is_symlink():
        raise ValueError(name)
    text = original.decode()
    for target, replacement in changes:
        if text.count(target) != 1:
            raise ValueError(target)
        text = text.replace(target, replacement)
    if f.read_bytes() not in (original, text.encode()):
        raise RuntimeError('Unexpected local edits in ' + name)
    if f.read_text() != text:
        f.write_text(text)

edit('bsd/kern/bsd_init.c', 'f2c92cac9169285a40020143dbe01abf4f0422c3087f59536f5361a99629e5e1', [
    ('\tload_init_program(p);', '''\tload_init_program(p);
\textern void loader_checkpoint(uint64_t);
\tloader_checkpoint(80);''')])
# Use the full late return path, including driver quiesce and kernel message buffer.
# Nested returns and ordinary errors retain their original reason.
edit('osfmk/arm64/loader_return.c', '59ea7555d0298069c37926a0bcf24ed6ded3bd6f5772395ce62fc7b1f1332a46', [
    ('void\nloader_return(void)\n{', 'static void\nloader_return_common(bool init_loaded)\n{'),
    ('\n\tloader_jump(0, 0);\n}', r'''
	if (init_loaded) {
		loader_log_puts("\n--- BOLT04 checkpoint 80 after load_init_program ---\n");
		loader_jump(2, 80);
		return;
	}
	loader_jump(0, 0);
}

void
loader_return(void)
{
	loader_return_common(false);
}'''),
    ('\t\tloader_jump(2, n);', '''		if (n == 80) {
			loader_return_common(true);
			return;
		}
		loader_jump(2, n);''')])

if timer:
    selector = Path(__file__).with_name('bolt_timer.h').read_text()
    edit('osfmk/arm64/gic_v3_irq.c', '70e015b5130d44aac3a9862fb4f01b2467312b013d69d2533080a45ec3cccfc9', [
        ('#define GIC_INTID_VTIMER        27          /* EL1 virtual timer PPI */',
         selector + '\nstatic uint32_t gic_vtimer_id = 27;\n#define GIC_INTID_VTIMER gic_vtimer_id'),
        ('uint32_t mine = 1u << GIC_INTID_VTIMER;', 'uint32_t mine;'),
        ('\t\tsimple_lock_init(&gic_spi_lock, 0);', """
        DTEntry chosen;
        const void *name = NULL;
        unsigned int length = 0;
        if (SecureDTLookupEntry(NULL, "/chosen", &chosen) == kSuccess &&
            SecureDTGetProperty(chosen, "darwin-board", &name, &length) == kSuccess) {
            gic_vtimer_id = bolt_timer_id(name, length, gicd_phys, gicr_phys);
        }
        simple_lock_init(&gic_spi_lock, 0);"""),
        ('\t/* System-register CPU interface */', '\tmine = 1u << GIC_INTID_VTIMER;\n\t/* System-register CPU interface */')])

env = dict(os.environ, XNU_SRC=str(tree), XNUDEPS=str(deps),
           HAKIOS_DEVICES=str(Path(__file__).resolve().parents[1] / 'boards'),
           KCONFIG_FRAGMENTS='qemu', JOBS='9', TOOLCHAIN='apple',
           XNU_CLANG_DIR='/Library/Developer/CommandLineTools/usr/bin',
           PATH='/opt/homebrew/bin:/Library/Frameworks/Python.framework/Versions/3.14/bin:/usr/bin:/bin:/usr/sbin:/sbin')
sdk = subprocess.check_output(['/usr/bin/xcrun','--sdk','macosx','--show-sdk-path'],text=True).strip()
env['DARWIN_SDK'] = sdk
link = deps / 'MacOSX26.5.sdk'
if not link.exists():
    link.symlink_to(sdk)
script = (hak / 'kernel/build-clt.sh').read_text()
script = script[:script.index('# --- 1. the tree')] + script[script.index('# A FocalTech'):]
script = script.replace('$(dirname "${BASH_SOURCE[0]}")/', 'kernel/')
(out / 'kernel.sh').write_text(script)
subprocess.run(['bash', str(out / 'kernel.sh')], cwd=hak, env=env, check=True)
kernel = tree / 'BUILD/obj/mach.development.bcm2837'
if b'BOLT04 checkpoint 80' not in kernel.read_bytes():
    raise RuntimeError('Missing kernel marker')
payload = out / 'payload'
payload.mkdir(exist_ok=True)
if timer:
    root = lab/'known-good/usb-log-test05/payload/root.img'
    if hashlib.sha256(root.read_bytes()).hexdigest()!='b11d2dc15390ec5a6531c2462e39e306e2e038d4cbc5324bc9374f9ea5aa7cc5':
        raise ValueError('Expected the archived Test 05 RAM disk')
    if (payload/'root.img').is_symlink():
        raise ValueError('Refusing to write through root.img link')
    shutil.copyfile(root,payload/'root.img')
for name in ('bin','lz','hakios','root.img'):
    if not (payload / name).exists():
        (payload / name).symlink_to(lab / name)
shutil.copyfile(kernel, payload / 'bolt.macho')
