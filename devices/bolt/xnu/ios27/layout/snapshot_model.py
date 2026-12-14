"""Relocate the snapshot, defaults migration and restore write paths in 24A446."""
from defaults_model import SBF
from startup_source import read_source
from frameworks import need
from entry_model import export, branch, page, resolve
from path_model import FOUNDATION
from inventory import audit
import restore_model

PINS={
    'main':(1254,'d4d6549d6ae6b32eb2ded90cd306f6283abd1709c34da637ad60632c1631a339'),
    'flags':(6,'5a360ea66718fd70916ef2e75487a50b1c731b5858cbaa2545ba7d21c5e86472'),
    'delete':(75,'aff397c0081ab960e5e9f8f5c661ebea53078020896343d162ff70cd09c5ee83'),
    'soft':(63,'bd76975544a56db32831fab5cca1b613e8467a09804a07f5202a02e407c8460b'),
    'alerts':(19,'5f9cd24b252431c640c253ea420d7cb134373d73f52eda518bc7a137eb609a7c'),
    'migrate':(155,'b32ce6256a63cab21a4a3b76f04c3976a4f4867cb312f34a4a6ec021eb50eb2f'),
}
KEYS={18:'SBShowVictoria',21:'SBHasAttemptedToSynchronizeCloudCriticalData',
      25:'com.apple.springboard.bkgndids',29:'SBCarrierDebuggingAlertVersion',
      33:'SBStackshotUIFeedback',37:'SBMostRecentFloatingApplicationState',
      41:'SBShouldShowAppLibraryOnBoardingAlert',45:'SBShouldShowAvocadoWidgetsOnBoardingAlert',
      49:'SBShouldShowPageHidingOnBoardingAlert',53:'SBHomeScreenPageHidingUIHasEverBeenShown',
      57:'SBShowInternalWidgets',66:'com.apple.chronod',70:'showInternalWidgets',
      99:'SBOrientationActuation',130:'com.apple.UIKit',134:'_UIDocumentPickerSettings'}
SYSTEM='_setClearSystemAppSnapshotsWhenLoaded:'
LEGACY='_setClearAllLegacySnapshotsWhenLoaded:'


def inspect(lab,report):
    s=read_source(lab,PINS,'Snapshot')
    main=s.code('main',report['sb_entry']['entry'])
    manifest=s.named(main+1017*4,'XBApplicationSnapshotManifest')
    app=s.named(main+1020*4,'SBApplicationController')
    for i in (1031,1042): need(s.named(main+i*4,'SBApplicationController')==app,'Controller ref')
    for i,name in [(1081,'NSUUID'),(1135,'NSURL')]: s.named(main+i*4,name)
    flags=s.code('flags',s.method(s.ptr(app),SYSTEM))
    need(s.method(s.ptr(app),LEGACY)==flags+12 and s.pair(flags)+1==s.pair(flags+12),'Snapshot flags')
    delete=s.code('delete',s.method(s.ptr(manifest),'deleteAllSystemSnapshots'))
    s.named(delete+29*4,'NSFileManager')
    s.selector(delete+31*4,'defaultManager')
    s.selector(delete+37*4,'removeItemAtPath:error:')
    local=export(s.cache,SBF,'_OBJC_CLASS_$_SBLocalDefaults')
    getter=s.code('soft',s.method(local,'softwareUpdateDefaults'))
    need(s.pair(getter+17*4)==getter+42*4 and s.pair(getter+24*4,8)==s.pair(getter+37*4)
         and s.pair(getter+28*4,4)==s.pair(getter+51*4,4) and s.u(s.pair(getter+28*4,4))==280
         and s.q(s.pair(getter+13*4,8))==0xc0000000,'Software defaults slot and block')
    cls=s.named(getter+47*4,'SBSoftwareUpdateDefaults')
    alerts=s.code('alerts',s.method(cls,'clearDeveloperInstallBrickAlerts'))
    for i,name in [(6,'7Day'),(9,'3Day'),(18,'Tomorrow')]:
        s.selector(alerts+i*4,'setDeveloperInstallBrickAlertShown'+name+'Warning:')
    migrate=s.code('migrate',s.method(local,'migrateAndRemoveOldDefaults'))
    s.named(migrate+13*4,'NSUserDefaults')
    for i,name in [(15,'standardUserDefaults'),(28,'removePersistentDomainForName:'),(60,'objectForKey:'),
                   (68,'initWithSuiteName:'),(73,'setObject:forKey:'),(83,'dictionaryRepresentation'),
                   (86,'allKeys'),(112,'containsString:'),(132,'initWithSuiteName:')]:
        s.selector(migrate+i*4,name)
    for i in (20,24,32,36,40,44,48,52,56,77,116,136): s.selector(migrate+i*4,'removeObjectForKey:')
    for a,items in [(migrate,KEYS),(main,{1024:'13A297',1035:'17A370'})]:
        for i,name in items.items():
            literal=s.pair(a+4*i)
            need(s.q(literal+24)==len(name) and s.string(s.ptr(literal+16))==name,'Snapshot literal '+name)
    key=s.ptr(s.ptr(s.pair(main+1142*4,8)))
    need(s.string(s.ptr(key+16))=='NSURLIsExcludedFromBackupKey','Restore backup key')
    need(resolve(s.cache,main+1099*4,s.u(main+1099*4))==export(s.cache,FOUNDATION,'_NSTemporaryDirectory'),
         'Restore temporary directory')
    s.named(main+1266*4,'SBChronoApplicationProcessStateObserver')
    s.selector(main+1268*4,'sharedInstance')
    for i,name in [(1012,'compareBuildVersion:withPrecision:'),(1019,'deleteAllSystemSnapshots'),
                   (1023,SYSTEM),(1034,LEGACY),(1045,LEGACY),(1028,'compareBuildVersionString:withPrecision:'),
                   (1039,'compareBuildVersionString:withPrecision:'),(1048,'softwareUpdateDefaults'),
                   (1051,'clearDeveloperInstallBrickAlerts'),(1054,'migrateAndRemoveOldDefaults'),
                   (1070,'stringRepresentation'),(1075,'setLastSystemBuildVersion:'),(1083,'UUID'),
                   (1086,'UUIDString'),(1091,'length'),(1095,'isEqualToString:'),(1103,'lastPathComponent'),
                   (1108,'stringByAppendingPathComponent:'),(1129,'writeToFile:atomically:encoding:error:'),
                   (1139,'fileURLWithPath:isDirectory:'),(1150,'setResourceValue:forKey:error:'),
                   (1162,'removeItemAtPath:error:'),(1168,'moveItemAtPath:toPath:error:'),
                   (1177,'setLastRestoreIdentifier:')]:
        s.selector(main+i*4,name)
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['snapshots'],'Changed snapshot inputs')
    base=arch=='baseline'
    trap,nop=0xd4200000,0xd503201f
    def frame(key,start,end,ret):
        w=list(b[key][start:end])
        if base:
            need(w[0]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Snapshot frame '+key)
            w[0]=nop
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else nop
        return w
    prior,calls,refs=parts['_lab_sb_prefix']
    need(len(prior)==1010 and calls.pop(1009)=='_lab_same_boot','Snapshot boundary')
    w=[*prior[:1007],*b['main'][1007:],0x14000003,prior[1008],prior[1009]]
    w[280]=0x14000000|(1255-280)
    # Fail closed on UUID generation errors and the unsupported logging/recovery paths.
    for i in (1092,1096): w[i]=(w[i]&~(0x7ffff<<5))|((1179-i)<<5)
    w[1179:1245]=[trap]*66
    calls.update({1012:'_lab_major_compare',1019:'_lab_snap_delete',1023:'_lab_snap_system',
        1028:'_lab_snap_compare',1034:'_lab_snap_legacy',1039:'_lab_snap_compare',1045:'_lab_snap_legacy',
        1048:'_lab_soft_get',1049:'_lab_sd_hold',1051:'_lab_alerts',1052:'_lab_sd_drop20',
        1054:'_lab_migrate_defaults',1055:'_lab_pdrop23',1056:'_lab_pdrop22',1057:'_lab_wall_list_drop21',
        1058:'_lab_release_x28',1060:'_lab_pdrop8',1062:'_lab_list_drop8',1063:'_lab_release_x27',
        1065:'_lab_manager_drop8',1067:'_lab_vdrop20',1068:'_lab_vdrop19',
        1070:'_lab_vstringRepresentation',1071:'_lab_vhold',1075:'_lab_write_build',1076:'_lab_vdrop19',
        1083:'_lab_uuid',1084:'_lab_phold',1086:'_lab_uuid_text',1087:'_lab_phold',1089:'_lab_pdrop20',
        1091:'_lab_uuid_length',1095:'_lab_uuid_equal',1099:'_lab_temp_root',1100:'_lab_phold',
        1103:'_lab_last_component',1104:'_lab_phold',1108:'_lab_temp_join',1109:'_lab_phold',
        1112:'_lab_temp_create',1113:'_lab_phold',1115:'_lab_pdrop23',1116:'_lab_pdrop22',
        1117:'_lab_pdrop20',1122:'_lab_pdrop8',1129:'_lab_temp_write',1132:'_lab_phold8',
        1139:'_lab_temp_url',1140:'_lab_phold',1150:'_lab_exclude',1153:'_lab_phold8',
        1155:'_lab_pdrop27',1162:'_lab_fm_remove',1168:'_lab_fm_move',1171:'_lab_phold8',
        1173:'_lab_pdrop23',1177:'_lab_write_restore',1246:'_lab_pdrop22',1248:'_lab_temp_close',
        1249:'_lab_pdrop21',1250:'_lab_pdrop19',1253:'_lab_manager_drop8',1256:'_lab_same_boot'})
    refs.update({1017:('_lab_manifest_class',8,0),1024:('_lab_first_floor',2,None),
                 1035:('_lab_second_floor',2,None),1081:('_lab_uuid_class',8,0),
                 1135:('_lab_url_class',8,0),1142:('_lab_backup_cell',8,8),1146:('_lab_yes',2,2)})
    for i in (1020,1031,1042): refs[i]=('_lab_controller_class',8,0)
    parts['_lab_sb_prefix']=(w,calls,refs)
    for i,kind in [(0,'system'),(3,'legacy')]:
        parts['_lab_snap_'+kind]=(b['flags'][i:i+3],{},{0:('_lab_flag_'+kind,8,'snapshot_flag')})
    # Disabled logging, successful directory removal. Out-of-scope error cases trap.
    delete=frame('delete',0,75,74)
    delete[15:28]=[trap]*13
    delete[44:68]=[trap]*24
    parts['_lab_snap_delete']=(delete,{6:'_lab_snap_path',7:'_lab_phold',9:'_lab_snap_log',
        10:'_lab_phold',13:'_lab_snap_quiet',28:'_lab_pdrop20',31:'_lab_default_manager',
        32:'_lab_fm_hold',37:'_lab_fm_remove',40:'_lab_phold8',42:'_lab_manager_drop21',
        68:'_lab_pdrop19',69:'_lab_pdrop20'},{29:('_lab_fm_class',8,0)})
    getter=frame('soft',0,42,36)
    if base: getter[11]=getter[19]=nop
    parts['_lab_soft_get']=(getter,{32:'_lab_identity',40:'_lab_soft_once_f' if base else '_dispatch_once'},
        {7:('_lab_stack_class',16,16),13:('_lab_block_flags',9,'flags'),17:('_lab_soft_make',16,None),
         20:('_lab_descriptor',8,None),24:('_lab_soft_once',8,8),28:('_lab_soft_offset',8,'offset'),
         37:('_lab_soft_once',0,None)})
    parts['_lab_soft_make']=(frame('soft',42,63,16),{7:'_lab_soft_alloc',20:'_lab_soft_previous'},
        {5:('_lab_soft_class',8,0),9:('_lab_soft_offset',9,'offset')})
    parts['_lab_alerts']=(frame('alerts',0,19,14),{6:'_lab_seven',9:'_lab_three',18:'_lab_tomorrow'},{})
    migrate=frame('migrate',0,155,153)
    migrate[107]=migrate[154]=trap
    links={9:('_lab_guard_cell',8,8),13:('_lab_sd_class',25,'defaults_receivers'),141:('_lab_guard_cell',9,9)}
    for i in KEYS:
        # Most literals go straight into x2. The orientation loop keeps its
        # search string in a callee-saved register across enumeration calls.
        reg=migrate[i]&31
        need(migrate[i+1]&0xffc003ff==0x91000000|(reg<<5)|reg,'Defaults literal register '+str(i))
        links[i]=(f'_lab_key{i}',reg,None)
    need(migrate[74:76]==migrate[57:59],'Widget key reuse')
    links[74]=links[57]
    m={15:'_lab_standard',16:'_lab_sd_hold',28:'_lab_remove_domain',60:'_lab_widget',61:'_lab_sd_hold',
       65:'_lab_suite_alloc',68:'_lab_suite_init',73:'_lab_put_widget',78:'_lab_sd_drop21',
       83:'_lab_dictionary',84:'_lab_sd_hold',86:'_lab_keys',87:'_lab_list_hold_keys',89:'_lab_sd_drop22',
       94:'_lab_enumerate',112:'_lab_contains',124:'_lab_enumerate',127:'_lab_list_drop_keys21',
       129:'_lab_suite_alloc',132:'_lab_suite_init',137:'_lab_sd_drop21',138:'_lab_sd_drop20',139:'_lab_sd_drop19'}
    for i in (20,24,32,36,40,44,48,52,56,77,116,136): m[i]='_lab_remove_key'
    parts['_lab_migrate_defaults']=(migrate,m,links)
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_SNAPSHOTS').replace('restore_ranges','snapshot_ranges')


def lines():
    return ['LIBKERNEL SB snapshots 2 system purges, 1 legacy flag, 4 threshold comparisons',
            'LIBKERNEL SB snapshots software slot 280, 1 provider, 9 alerts reset, 3 migrations',
            'LIBKERNEL SB snapshots 2 widget transfers, 3 orientation keys removed, 3 UIKit resets',
            'LIBKERNEL SB snapshots 3 build and restore writes, 3 files reopened, 1 matching boot untouched']


def continuation(c,entry,result):
    result['snapshots'].update(executed=True,stop=1254,thresholds=['13A297','17A370'],
                               defaults='guest suites',restore='disposable ramfs')
    for item in result['restore_continuations']['selectors']:
        item['executed']=item['word']<1254
    stub=branch(entry+1268*4,audit.u32(c.read(entry+1268*4,4),0))
    addr=page(stub,audit.u32(c.read(stub,4),0))+(audit.u32(c.read(stub+4,4),0)>>10&4095)
    need(audit.string(c.read(addr,64),0)=='sharedInstance','Next observer selector')
    result['chrono']={'owner':'SBChronoApplicationProcessStateObserver','executed':False,'word':1268,'selector':'sharedInstance'}


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['snapshots'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Snapshot source '+key,'Unexpected snapshot control failure '+str(exc))
            else: raise AssertionError('Accepted changed snapshot input '+key)
    print('PASS',len(report['snapshots']),'altered snapshot ranges rejected')
