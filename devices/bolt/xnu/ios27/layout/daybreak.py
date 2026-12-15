"""Local, guest-rendered Daybreak home screen on the paired QEMU profiles."""
import argparse, hashlib, json, os, queue, re, signal, socket, subprocess, tempfile, threading, time, zlib
from pathlib import Path
import test_layout as layout
import entry_model
from phone_pair import PHONES, check_profile
from panel_capture import panel_base, encode
from frameworks import need

LAB=Path.home()/'.local/share/bolt-xnu'
WORK=LAB/'storage-lab/pac-kernel/daybreak'
MODE='baseline'


def build():
    WORK.mkdir(parents=True,exist_ok=True)
    _,_,reuse,*features=layout.options([None,str(LAB),'--sb-notifications'])
    disk,report=layout.reference(LAB,WORK,*features)
    out=WORK/MODE
    root=layout.stage(LAB,out,MODE,report,reuse,home=True)
    entry_model.verify_binary(LAB,out/'build/dyld',entry_model.inputs(LAB,WORK,report),
                              layout.defaults_model.plan(LAB,report,MODE))
    efi=layout.package(LAB,WORK,MODE,root,virtio_disk=True)
    layout.fw.compare(LAB,WORK,report,[MODE])
    (WORK/'reference.json').write_text(json.dumps(report,indent=2)+'\n')
    (WORK/'inputs.json').write_text(json.dumps(dict(disk=str(disk),efi=str(efi),sha=layout.digest(efi))))
    print('Built Daybreak',efi,flush=True)

FRAME=re.compile(r'^DAYBREAK frame (\d+) focus (\d+) open (\d+) row (\d+) tasks (\d+) tally (\d+) night (\d+)\n',re.M)
KEYS='wasdeh1234q'


def snapshot(path,base,phone):
    out=path.with_suffix('.bgra')
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(12)
        sock.connect(str(path))
        with sock.makefile('rb') as reader:
            need('QMP' in json.loads(reader.readline()),'Missing QEMU greeting')
            def command(name,**args):
                sock.sendall(json.dumps(dict(execute=name,arguments=args)).encode()+b'\n')
                while True:
                    reply=json.loads(reader.readline())
                    if 'event' not in reply: break
                need('return' in reply,str(reply))
            command('qmp_capabilities')
            command('pmemsave',val=base,size=phone.stride*phone.height,filename=str(out))
    return encode(out.read_bytes(),phone)


def boot(lab,image,cpu,log,phone,disk,seconds,*,exchange,cancel=None):
    # Only per-run temporary firmware and the local Unix socket are writable.
    need(disk.is_file() and not disk.is_symlink() and not re.search(r'[\s,]',str(disk)),'Invalid cache image')
    log.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(dir='/tmp') as tmp:
        path=Path(tmp)/'panel.sock'
        extra=('-global virtio-mmio.force-legacy=false '
               f'-drive file={disk},format=raw,if=none,id=policy,readonly=on '
               f'-device virtio-blk-device,drive=policy -qmp unix:{path},server=on,wait=off')
        cmd=['bash',lab/'hakios/tools/bolt-test.sh','--interactive','--log',log,'--qemu',extra,image]
        env=dict(os.environ,QEMU_CPU=cpu,QEMU_MEMORY=f'{phone.memory}M',QEMU_ACCEL='tcg,tb-size=384')
        with log.with_suffix('.err').open('w') as errors:
            proc=subprocess.Popen(cmd,cwd=lab,env=env,start_new_session=True,stdin=subprocess.PIPE,
                                  stdout=subprocess.DEVNULL,stderr=errors)
        try:
            deadline=time.monotonic()+seconds
            index=0
            closing=False
            while True:
                if cancel and cancel.is_set(): return ''
                need(proc.poll() is None,'VM exited early, see '+str(log.with_suffix('.err')))
                text=log.read_text(errors='replace').replace('\r','') if log.exists() else ''
                for marker in ('panic(','Window transport failure','LIBKERNEL failed','Synchronous Exception'):
                    need(marker not in text,phone.name+' '+marker+' in '+str(log))
                if 'a shell on the console' in text:
                    need(closing and 'DAYBREAK closed' in text,'Reached shell before completing UI test')
                    return text
                matches=FRAME.findall(text)
                if not closing and len(matches)>index:
                    state=tuple(map(int,matches[-1]))
                    need(len(matches)==index+1 and state[0]==index,'Unexpected frame sequence')
                    png=snapshot(path,panel_base(text,phone),phone)
                    key=exchange(state,png)
                    need(len(key)==1 and key in KEYS,'Unknown local input')
                    closing=key=='q'
                    proc.stdin.write(key.encode())
                    proc.stdin.flush()
                    time.sleep(.05)
                    proc.stdin.write(b'\n')
                    proc.stdin.flush()
                    index+=1
                    deadline=time.monotonic()+30
                need(time.monotonic()<deadline,f'{phone.name} timed out at frame {index}, see {log}')
                time.sleep(.05)
        finally:
            proc.stdin.close()
            if proc.poll() is None:
                proc.terminate()
                try: proc.wait(timeout=2)
                except subprocess.TimeoutExpired: pass
            try: os.killpg(proc.pid,signal.SIGTERM)
            except ProcessLookupError: pass
            proc.wait(timeout=5)


# Each step describes the expected state before sending one input.
SCRIPT=[
    ('d',(0,0,0,0,0,0)), ('e',(1,0,0,0,0,0)), ('e',(1,1,0,0,0,0)),
    ('h',(1,1,0,0,1,0)), ('1',(1,0,0,0,1,0)), ('s',(0,1,0,0,1,0)),
    ('e',(0,1,1,0,1,0)), ('h',(0,1,1,2,1,0)), ('3',(0,0,1,2,1,0)),
    ('e',(2,1,1,2,1,0)), ('h',(2,1,1,2,1,1)), ('4',(2,0,1,2,1,1)),
    ('h',(3,1,1,2,1,1)), ('2',(3,0,1,2,1,1)), ('q',(1,1,1,2,1,1)),
]


# SHA-256 over raw RGB scanlines from the paired guest displays.
PANELS={
    'bolt':{
        0:'fd889debc6e5c07c828bc2b5555934c1a2f6fce02b551352045c179b5eb633dd',
        3:'8b713d7a56dd17347e4923a0921849633664b9d57fdc8fb795c2f96ec1facf4a',
        7:'eb60054033c418cd4ec0be82a40cb749786bcf432aab61fbbe6a56c7266b06d9',
        11:'94068316ed438999437bb9bf815c6a8f2f6761d16f0210c19e35bb8bbf9631dc',
        12:'aeab5d43894000fcb555f74e4a84a07958f91cd512ca38ef00f4f366a0eec652',
    },
    'apollo':{
        0:'0c73512dc49082033bbb1229a7eae02672a6eb94721219f8282dd1df6a71a6d8',
        3:'323609088dcd90c56ded8f814ea7a6182f688a4928f8e472bf235bf073fe96dd',
        7:'9690dac775856313b946c7c3bfb3d4bb9f4da16982235f841a8557154cb27307',
        11:'de3dd8a22c4a6278b9a476bf103cd4b4e09fd480ff6262d8e2eeb84a1be44ef9',
        12:'62f9b97b298457847c1e055e0c8782da27e33b1ad27ada923b5a8637296512fd',
    },
}


def scripted(lab,image,cpu,log,phone,disk,seconds):
    images=[]
    def exchange(state,png):
        i=state[0]
        key,expected=SCRIPT[i]
        need(state[1:]==expected,('Unexpected guest state',log.name,state,expected))
        digest=hashlib.sha256(zlib.decompress(png[41:-16])).hexdigest()
        need(not images or digest!=images[-1],'Unchanged panel after input '+str(i))
        if i==8: need(digest==images[0],'Returned home pixels changed')
        images.append(digest)
        if i in PANELS[phone.name]:
            log.with_suffix(f'.{i}.png').write_bytes(png)
            need(digest==PANELS[phone.name][i],f'Unexpected {phone.name} pixels on frame {i}')
        print(log.stem,state,key,flush=True)
        return key
    text=boot(lab,image,cpu,log,phone,disk,seconds,exchange=exchange)
    need(len(images)==len(SCRIPT),'Incomplete UI check')
    return text


def inputs():
    manifest=json.loads((WORK/'inputs.json').read_text())
    efi,disk=Path(manifest['efi']),Path(manifest['disk'])
    need(layout.digest(efi)==manifest['sha'],'Changed Daybreak build')
    return efi,disk,json.loads((WORK/'reference.json').read_text())


def check():
    efi,disk,report=inputs()
    def validate(text):
        layout.check(text,MODE,report,True)
        return f'Daybreak {len(SCRIPT)} frames and clean exit'
    (WORK/'summary.log').unlink(missing_ok=True)
    results=layout.run_profiles(LAB,efi,WORK,MODE,['profile-core'],validate,
                                disk=disk,seconds=180,capture=True,display=scripted)
    (WORK/'summary.log').write_text('\n'.join(results)+'\n')


def hit(state,x,y):
    """Translate a tap in guest surface coordinates into one local action."""
    _,focus,opened,*_=state
    if y>=2140: return 'h' if opened or y>=2270 else 'e'
    if not opened:
        if 1660<=y<=2040 and 61<=x<1065: return str(1+(x-61)//251)
        if 2070<=y<2140: return 'e'
    elif focus==0 and 116<=x<1009 and 906<=y<1509:
        if (y-906)%214<175: return str(1+(y-906)//214)
    elif focus==1 and 1270<=y<1525:
        if 175<=x<525: return 'a'
        if 599<=x<949: return 'd'
    elif focus==2 and 250<=x<875 and 1270<=y<1490: return 'e'
    return None


def viewer(smoke=False):
    import tkinter as tk
    from phone_pair import prepare
    efi,disk,report=inputs()
    root=tk.Tk()
    root.title('Daybreak  /  Darwin on QEMU')
    root.configure(bg='#10152a')
    root.resizable(False,False)
    events=queue.Queue()
    stop=threading.Event()
    panes=[]
    workers=[]
    failures=[]
    scale=max(3,(2560+max(480,root.winfo_screenheight()-215)-1)//max(480,root.winfo_screenheight()-215))
    mappings={'Left':'a','Right':'d','Up':'w','Down':'s','Return':'e','space':'e',
              'Escape':'h','BackSpace':'h','Home':'h','1':'1','2':'2','3':'3','4':'4'}
    def send(i,key):
        pane=panes[i]
        if key and pane['ready'] and not stop.is_set():
            pane['ready']=False
            pane['queue'].put(key)
    def tap(i,event):
        panel=panes[i]['panel']
        panel.focus_set()
        state=panes[i]['state']
        if state:
            send(i,hit(state,event.x*1125//panel.winfo_width(),event.y*2436//panel.winfo_height()))
    def run(i,phone):
        def exchange(state,png):
            events.put(('frame',i,(state,png)))
            while not stop.is_set():
                try: return panes[i]['queue'].get(timeout=.1)
                except queue.Empty: pass
            return 'q'
        try:
            folder=WORK/('smoke' if smoke else 'viewer')/phone.name
            image=prepare(LAB,efi,phone,folder,True)
            if stop.is_set(): return
            text=boot(LAB,image,phone.core,folder/'console.log',phone,disk,180,exchange=exchange,cancel=stop)
            if not stop.is_set():
                memory=check_profile(text,phone)
                layout.check(text,MODE,report,True)
                need('DAYBREAK closed' in text,'Missing guest completion')
                print(f'PASS {phone.name} {phone.core} viewer {memory} MiB',flush=True)
                events.put(('done',i,None))
        except Exception as error:
            if not stop.is_set(): events.put(('error',i,str(error)[:220]))
    for i,phone in enumerate(PHONES):
        title=('Razer Phone 2','Mi 10T')[i]
        header=tk.Label(root,text=title+'    /    Booting XNU',font=('Helvetica Neue',14,'bold'),
                        bg='#10152a',fg='#d1d7fc',pady=10)
        header.grid(row=0,column=i)
        panel=tk.Canvas(root,width=phone.width//scale,height=phone.height//scale,
                        highlightthickness=2,highlightbackground='#29334c',highlightcolor='#75e9ca',
                        background='#171d34',bd=0,takefocus=True)
        panel.grid(row=1,column=i,padx=12)
        panel.create_text(phone.width//scale//2,phone.height//scale//2,text='Starting Darwin…',
                          fill='#e5eaff',font=('Helvetica Neue',16))
        panes.append(dict(panel=panel,header=header,title=title,queue=queue.Queue(),ready=False,state=None))
        panel.bind('<Button-1>',lambda e,i=i:tap(i,e))
        panel.bind('<KeyPress>',lambda e,i=i:send(i,mappings.get(e.keysym)))
        workers.append(threading.Thread(target=run,args=(i,phone)))
    tk.Label(root,text='Click a screen   •   Arrows to move   •   Enter to select   •   Esc for home',
             font=('Helvetica Neue',12),bg='#10152a',fg='#d1d7fc',pady=12).grid(row=2,column=0,columnspan=2)
    def close():
        stop.set()
        root.destroy()
    def drain():
        while not events.empty():
            kind,i,item=events.get()
            pane=panes[i]
            panel=pane['panel']
            title=pane['title']
            if kind=='error':
                failures.append(item)
                panel.delete('all')
                panel.create_text(panel.winfo_width()//2,150,text=item,fill='#ffbd9c',width=panel.winfo_width()-30)
                pane['header'].configure(text=title+'    /    Stopped')
                if smoke: return close()
            elif kind=='done':
                pane['done']=True
                if all(p.get('done') for p in panes): return close()
            else:
                state,png=item
                photo=tk.PhotoImage(data=png,format='png').subsample(scale,scale)
                panel.delete('all')
                panel.create_image(0,0,anchor='nw',image=photo)
                pane.update(image=photo,state=state,ready=True)
                pane['header'].configure(text=title+'    /    '+('App' if state[2] else 'Home'))
                if smoke:
                    # Exercise the same canvas binding as a person using the viewer.
                    test=[((0,0,0),(940,1800)),((3,1,0),(560,2220)),((3,0,0),(685,1800)),
                          ((2,1,0),(562,1380)),((2,1,1),(562,2220)),((2,0,1),None)]
                    expected,point=test[state[0]]
                    need((state[1],state[2],state[6])==expected,'Viewer state '+str(state))
                    if point:
                        panel.event_generate('<Button-1>',x=point[0]*panel.winfo_width()//1125,
                                             y=point[1]*panel.winfo_height()//2436)
                    else: send(i,'q')
        root.after(20,drain)
    def failed(kind,error,traceback):
        failures.append(str(error))
        close()
    root.report_callback_exception=failed
    root.protocol('WM_DELETE_WINDOW',close)
    panes[0]['panel'].focus_set()
    for worker in workers: worker.start()
    if smoke: root.after(180000,lambda:failed(None,'Viewer timeout',None))
    root.after(20,drain)
    try: root.mainloop()
    finally:
        stop.set()
        for worker in workers: worker.join()
    need(not failures,failures)
    if smoke:
        need(all(p.get('done') for p in panes),'Viewer closed before completion')
        print('PASS both viewer panels, five taps each and clean guest shutdown')


if __name__=='__main__':
    os.umask(0o077)
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build',action='store_true',help='Rebuild the guest before launching')
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument('--check',action='store_true',help='Run both profiles headlessly')
    mode.add_argument('--smoke',action='store_true',help='Test the two visible panels and their input bindings')
    args=parser.parse_args()
    if args.build or not (WORK/'inputs.json').exists(): build()
    if args.check: check()
    else: viewer(args.smoke)
