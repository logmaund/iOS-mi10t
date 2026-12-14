"""Reference for the project's four outcomes. No device settings are read."""
SCENARIOS=('cold','flags off','flags on','clean','failed','crashed')
OUTCOMES=('blocked','deferred','waiting','start')


def choice(value,flag):
    while isinstance(value,dict):
        tests=[k for k in ('#IfFeatureFlagDisabled','#IfFeatureFlagEnabled') if k in value]
        if len(tests)!=1 or flag is None or '#Then' not in value or set(value)-{tests[0],'#Then','#Else'}:
            return None
        take=flag if tests[0].endswith('Enabled') else not flag
        value=value['#Then'] if take else value.get('#Else',False)
    return value if type(value) is bool else None


def decision(job,scenario):
    flag={'flags on':True,'flags off':False}.get(scenario)
    disabled=choice(job.get('Disabled',False),flag)
    if disabled: return 'blocked'
    if disabled is None or any(k.startswith(('LimitLoad','_LimitLoad')) for k in job):
        return 'deferred'
    exited=scenario in ('clean','failed','crashed')
    if not exited and job.get('RunAtLoad'): return 'start'
    keep=job.get('KeepAlive',False)
    if type(keep) is dict and '#Then' not in keep:
        if keep.get('AfterInitialDemand') and not exited: return 'waiting'
        if set(keep)-{'SuccessfulExit','Crashed','PathState','AfterInitialDemand'}: return 'deferred'
        if exited and any(keep.get(k) is (scenario==s)
                          for k,s in [('SuccessfulExit','clean'),('Crashed','crashed')]):
            return 'start'
        if keep.get('PathState'): return 'deferred'
        return 'waiting'
    result=choice(keep,flag)
    return 'deferred' if result is None else 'start' if result else 'waiting'


def decisions(records):
    rows=[]
    for scenario in SCENARIOS:
        results=[decision(j,scenario) for j in records.values()]
        h=14695981039346656037
        for result in results:
            h=((h^OUTCOMES.index(result))*1099511628211)&0xffffffffffffffff
        rows.append(('policy '+scenario+' '+' '.join(str(results.count(k)) for k in OUTCOMES),h))
    return rows


def catalog_report(records):
    jobs=[]
    for path,job in records.items():
        gates=[k for k in job if k.startswith(('LimitLoad','_LimitLoad'))]
        if isinstance(job.get('Disabled'),dict): gates.append('Disabled condition')
        keep=job.get('KeepAlive')
        if isinstance(keep,dict):
            if 'PathState' in keep: gates.append('KeepAlive path')
            if '#Then' in keep: gates.append('KeepAlive condition')
        jobs.append(dict(path=path,label=job['Label'],mach_services=len(job.get('MachServices',{})),
                         inputs=gates,model={s:decision(job,s) for s in SCENARIOS}))
    return dict(scope='24A446 project policy simulation only. No Apple jobs launched.',
                scenarios={s:{o:sum(row['model'][s]==o for row in jobs) for o in OUTCOMES}
                           for s in SCENARIOS},jobs=jobs)
