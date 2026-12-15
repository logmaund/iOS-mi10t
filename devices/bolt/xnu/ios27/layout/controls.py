"""Verify paired loader inputs, embedded code and every stage of the transcript."""
import json, os, sys
from pathlib import Path
from test_layout import (reference,header,need,DISK_SHA,MATRIX,
                         digest,payload,check,transcript,options,apple_build,MODES)
import frameworks as fw
from phone_pair import reports,targets
from build import kernel
from profiles import compare
from fixtures import inspect_client
from startup import inspect, ALPHA, BETA
from fixture import SYSTEM


def verify(lab,work,reuse=False,apple=False,callbacks=False,libraries=False,threads=False,sync=False,dispatch=False,blocks=False,mainqueue=False,runloop=False,rpc=False,frameworks=False,channel=False,queues=False,scheduling=False,buffers=False,xpc_data=False,values=False,endpoints=False,objects=False,transfer=False,registry=False,strings=False,syscalls=False,objc_runtime=False,tagged=False,methods=False,lookup=False,instances=False,ivars=False,properties=False,sb_entry=False,defaults=False,priority=False,users=False,io=False,sqlite=False,language=False,version=False,paths=False,restore=False,migration=False,wallpaper=False,snapshots=False,chrono=False,uikit=False,events=False,workspace=False,composition=False,controller=False,splash=False,buttons=False,restart=False,appearance=False,preferences=False,policy=False,alerts=False,notification_center=False,scene_space=False,scene_holder=False,visibility=False,scene_queue=False,root_layout=False,root_init=False,teardown=False,weak_table=False,trait_lookup=False,auto_init=False,lifetime=False,construct=False,scene_assistant=False,delegate_context=False,extended_srgb=False,colour_store=False,animation_registry=False):
    _,report=reference(lab,work,apple,callbacks,libraries,threads,sync,dispatch,blocks,mainqueue,runloop,rpc,frameworks,channel,queues,scheduling,buffers,xpc_data,values,endpoints,objects,transfer,registry,strings,syscalls,objc_runtime,tagged,methods,lookup,instances,ivars,properties,sb_entry,defaults,priority,users,io,sqlite,language,version,paths,restore,migration,wallpaper,snapshots,chrono,uikit,events,workspace,composition,controller,splash,buttons,restart,appearance,preferences,policy,alerts,notification_center,scene_space,scene_holder,visibility,scene_queue,root_layout,root_init,teardown,weak_table,trait_lookup,auto_init,lifetime,construct,scene_assistant,delegate_context,extended_srgb,colour_store,animation_registry)
    if frameworks:
        from framework_controls import check_object_symbols,check_tables
        fw.compare(lab,work,report,MATRIX,check_objects=check_object_symbols if objects else None)
    lines=(work/'summary.log').read_text().splitlines()
    need(json.loads((work/'reference.json').read_text())==report,'Layout inventory')
    boots=rejected=init_rejected=0
    for name,cpus in MATRIX.items():
        case=work/name
        out=case/'build'
        app,libs,_=payload(name)
        if apple: apple_build.verify(lab,out,name,callbacks,libraries,threads,sync,dispatch,blocks,mainqueue,runloop,rpc,channel,queues,scheduling,buffers,xpc_data,values,endpoints,objects,transfer,registry,strings,syscalls,objc_runtime,tagged,lookup,instances,ivars,properties,sb_entry,defaults,priority,users,io,sqlite,language,version,paths,restore,migration,wallpaper,snapshots,chrono,uikit,events,workspace,composition,controller,splash,buttons,restart,appearance,preferences,policy,alerts,notification_center,scene_space,scene_holder,visibility,scene_queue,root_layout,root_init,teardown,weak_table,trait_lookup,auto_init,lifetime,construct,scene_assistant,delegate_context,extended_srgb,colour_store,animation_registry)
        if name=='baseline':
            inspect_client(out/app,lab/'bin')
        else:
            slots=compare(out/app)
            need(len(slots)==212 and sum(s[0]=='bind' for s in slots)==10 and
                 len(set(slots[7:]))==205,'ARM64e slots')
            inspect(out/'libAlphaEdge.dylib',ALPHA,BETA,SYSTEM)
            inspect(out/'libBeta.dylib',BETA,None,SYSTEM)
        root=case/'vm/root.img'
        image=root.read_bytes()
        need((out/'launch.h').read_text()==header(report,reuse),'Compiled layout constants')
        for path in [app,'dyld',*libs.values()]:
            need(image.count((out/path).read_bytes())==1,'Wrong embedded file '+path)
        if reuse:
            supervisor=(case/'vm/fixtures/bin/supervisor').read_bytes()
            need(supervisor and image.count(supervisor)==1 and b'/bin/linked\0' in supervisor,
                 'Missing exec supervisor')
            if rpc:
                provider=(case/'vm/fixtures/bin/rpc_scale').read_bytes()
                need(provider and image.count(provider)==1 and b'/bin/rpc_scale\0' in supervisor,
                     'Missing scale provider')
        loader=(out/'dyld').read_bytes()
        need(all(s.encode()+b'\0' in loader for s in [*report['roots'],report['entry']]),
             'Missing loader metadata')
        efi=case/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        source=lab/'known-good/usb-log-test11/payload/bolt.macho' if name=='baseline' else work.parent/'xnu'/kernel
        ram=(case/'standalone/ram.bin').read_bytes()
        need(lines.count(f'{name} root SHA-256 {digest(root)}')==1 and
             lines.count(f'{name} EFI SHA-256 {digest(efi)}')==1 and
             lines.count(f'{name} disk SHA-256 {DISK_SHA}')==1 and
             ram.count(image)==ram.count(source.read_bytes())==1,'Kernel, disk or EFI mismatch')
        for phone,cpu,path,text,outcome in reports(efi,work,name,cpus,lines):
            need(check(text,name,report,reuse)==outcome,'Layout boot result')
            if auto_init:
                from root_model import verify_stop
                rows=text.splitlines()
                slots=[i for i,line in enumerate(rows) if line.startswith('ROOTINIT ')]
                need(len(slots)==(22 if animation_registry else 20 if colour_store else 18 if extended_srgb else 16 if delegate_context else 15 if scene_assistant else 14 if construct else 12 if lifetime else 10),'Initialization checkpoint count')
                for j,i in enumerate(slots):
                    bad=[rows[:i]+rows[i+1:],rows[:i]+[rows[i]]+rows[i:]]
                    if j:
                        swapped=rows.copy()
                        k=slots[j-1]
                        swapped[i],swapped[k]=swapped[k],swapped[i]
                        bad.append(swapped)
                    for altered in bad:
                        try: verify_stop('\n'.join(altered),teardown,weak_table,trait_lookup,auto_init,lifetime,construct,scene_assistant,delegate_context,extended_srgb,colour_store,animation_registry)
                        except ValueError: init_rejected+=1
                        else: raise AssertionError((path,rows[i]))
            boots+=1
            expected=transcript(name,report,reuse)
            terms=[s for s in expected if not s.startswith('fork: ')]
            terms+=['ran it and exited with '+('0' if reuse else '57'),'Rave24A446.D52gSystemCryptex','a shell on the console']
            # Mutate each occurrence, including repeated launches.
            positions={}
            for term in terms:
                start=text.index(term,positions.get(term,0))
                positions[term]=start+len(term)
                altered=text[:start]+'missing'+text[start+len(term):]
                try: check(altered,name,report,reuse)
                except ValueError: rejected+=1
                else: raise AssertionError((path,term))
    need(boots==sum(len(targets(c)) for c in MATRIX.values())==sum(l.startswith('PASS ') for l in lines),
         'Layout matrix incomplete')
    if frameworks:
        check_tables()
        fw.write_comparison(lab,work,report,MATRIX,payload)
    if values:
        import subprocess, tempfile
        with tempfile.TemporaryDirectory(dir=work) as tmp:
            binary=Path(tmp)/'value-check'
            subprocess.run(['/usr/bin/clang','-O2','-Wall','-Wextra','-Werror',
                            *(['-DLAB_ENDPOINTS'] if endpoints else []),
                            *(['-DLAB_OBJECTS'] if objects else []),
                            *(['-DLAB_TRANSFER'] if transfer else []),
                            '-I',lab/'hakios/tools/qemu-init',Path(__file__).with_name('value_controls.c'),
                            '-o',binary],check=True)
            subprocess.run([binary],check=True)
            if registry:
                bootstrap_binary=Path(tmp)/'bootstrap-check'
                subprocess.run(['/usr/bin/clang','-O2','-Wall','-Wextra','-Werror',
                                '-I',lab/'hakios/tools/qemu-init',Path(__file__).with_name('bootstrap_controls.c'),
                                '-o',bootstrap_binary],check=True)
                subprocess.run([bootstrap_binary],check=True)
                print('PASS bootstrap names, receive descriptors and transaction drain controls')
        print('PASS typed dictionary grammar, truncations, UTF-8 and size limits')
    if strings:
        from string_controls import verify_strings,write_shared_report
        verify_strings(work)
        write_shared_report(work,report)
    if objc_runtime:
        import subprocess, tempfile
        here=Path(__file__).resolve().parent
        with tempfile.TemporaryDirectory(dir=work) as tmp:
            binary=Path(tmp)/'objc-native'
            subprocess.run(['/usr/bin/clang','-O2','-Wall','-Wextra','-Werror','-fno-objc-arc',
                            '-fno-objc-exceptions','-framework','Foundation',here/'objc_controls.m',
                            here/'libkernel/libs/objc_client.m','-o',binary],check=True)
            subprocess.run([binary],check=True)
    if tagged:
        from tagged_controls import verify_tags
        verify_tags(lab,work,report)
        if not methods:
            from cache_classes import write_catalog
            write_catalog(lab,work,report)
    if methods:
        from method_index import verify_methods
        verify_methods(lab,work,report)
    if lookup:
        from cache_lookup import verify_lookup
        verify_lookup(work,report)
    if instances:
        from instance_model import verify_instances
        verify_instances(work,report)
    if ivars:
        from ivar_index import verify_ivars
        verify_ivars(lab,work,report)
    if properties:
        from property_index import verify_properties
        verify_properties(lab,work,report)
    if sb_entry:
        from entry_model import verify_entry
        verify_entry(lab,work,report)
    if priority:
        from priority_model import verify_abi
        verify_abi(lab,work)
    if io:
        from io_model import verify_abi as verify_io_abi
        verify_io_abi(lab,work)
    if sqlite:
        from sqlite_model import verify_controls
        verify_controls(lab,work,report)
    if language:
        from language_model import verify_inputs
        verify_inputs(lab,report)
    if version:
        from version_model import verify_inputs
        verify_inputs(lab,report)
    if paths:
        from path_model import verify_inputs
        verify_inputs(lab,work,report)
    if restore:
        from restore_model import verify_inputs
        verify_inputs(lab,work,report)
    if migration:
        from migration_model import verify_inputs
        verify_inputs(lab,report)
    if wallpaper:
        from wallpaper_model import verify_inputs
        verify_inputs(lab,report)
    if snapshots:
        from snapshot_model import verify_inputs
        verify_inputs(lab,report)
    if chrono:
        from chrono_model import verify_inputs
        verify_inputs(lab,report)
    if uikit:
        from uikit_model import verify_inputs
        verify_inputs(lab,report)
    if events:
        from event_model import verify_inputs
        verify_inputs(lab,report)
    if workspace:
        from workspace_model import verify_inputs
        from panel_capture import verify_panels
        verify_inputs(lab,report)
        if composition:
            from composition_model import verify_inputs
            verify_inputs(lab,report)
        if controller:
            from controller_model import verify_inputs
            verify_inputs(lab,report)
        if splash:
            from splash_model import verify_inputs
            verify_inputs(lab,report)
        if buttons:
            from buttons_model import verify_inputs
            verify_inputs(lab,report)
        if restart:
            from restart_model import verify_inputs
            verify_inputs(lab,report)
        if appearance:
            from appearance_model import verify_inputs
            verify_inputs(lab,report)
        if preferences:
            from preferences_model import verify_inputs
            verify_inputs(lab,report)
        if policy:
            from policy_model import verify_inputs
            verify_inputs(lab,report)
        if alerts:
            from alerts_model import verify_inputs
            verify_inputs(lab,report)
        if notification_center:
            from notification_model import verify_inputs
            verify_inputs(lab,report)
        verify_panels(work,composition,visibility,root_layout)
    if auto_init:
        need(init_rejected==boots*(65 if animation_registry else 59 if colour_store else 53 if extended_srgb else 47 if delegate_context else 44 if scene_assistant else 41 if construct else 35 if lifetime else 29),'Initialization trace controls')
        print(f'PASS {init_rejected} missing, duplicate or reordered initialization records rejected')
    mode=list(MODES)[sum((reuse,apple,callbacks,libraries,threads,sync,dispatch,blocks,mainqueue,runloop,rpc,frameworks,channel,queues,scheduling,buffers,xpc_data,values,endpoints,objects,transfer,registry,strings,syscalls,objc_runtime,tagged,methods,lookup,instances,ivars,properties,sb_entry,defaults,priority,users,io,sqlite,language,version,paths,restore,migration,wallpaper,snapshots,chrono,uikit,events,workspace,composition,controller,splash,buttons,restart,appearance,preferences,policy,alerts,notification_center,scene_space,scene_holder,visibility,scene_queue,root_layout,root_init,teardown,weak_table,trait_lookup,auto_init,lifetime,construct,scene_assistant,delegate_context,extended_srgb,colour_store,animation_registry))].lstrip('-') or 'layout'
    print(f'PASS {boots} {mode} boots, {rejected} altered transcripts rejected')


if __name__=='__main__':
    os.umask(0o077)
    verify(*options(sys.argv))
