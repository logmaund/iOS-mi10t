// Exercise the generated offline browser without a DOM dependency.
const fs = require('node:fs')
const vm = require('node:vm')
const path = require('node:path')
const assert = require('node:assert/strict')
const html = fs.readFileSync(path.join(process.argv[2], 'property-browser.html'),'utf8')
const template = fs.readFileSync(path.join(__dirname,'property_browser.html'),'utf8')
const [head,tail]=template.split('__PROPERTIES__')
assert(html.startsWith(head) && html.endsWith(tail))
function node(){
    return {children:[],value:'',append(child){this.children.push(child)},replaceChildren(){this.children=[]}}
}
const nodes = new Map()
function get(id){
    if(!nodes.has(id)) nodes.set(id,node())
    return nodes.get(id)
}
get('scope').value='live'
const context=vm.createContext({document:{createElement:node,getElementById:get}})
const run=source=>vm.runInContext(source,context,{timeout:3000})
run(html.split('<script>')[1].split('</script>')[0])
assert.equal(run('rows.length'),16096)
assert.equal(run('new Set(live.map(r=>r[0])).size'),260)
assert.equal(run('filtered.length'),762)
assert.equal(get('rows').children.length,40)
get('next').onclick()
assert.equal(run('page'),1)
get('back').onclick()
assert(get('back').disabled)
for(const [scope,count] of [['read/write',480],['read only',282],['other',15334],['all',16096]]){
    get('scope').value=scope
    get('scope').onchange()
    assert.equal(run('filtered.length'),count)
}
get('sample').onclick()
assert(run("filtered.some(r=>r[5]==='setPlayingAudio:' && !r[7])"))
get('reset').onclick()
get('query').value='isRestoringIcon'
get('query').oninput()
assert(run("filtered.some(r=>r[0]==='SBApplication' && r[5]==='setRestoringIcon:' && r[7])"))
get('query').value='NoSuchLabProperty'
get('query').oninput()
assert(get('next').disabled && get('back').disabled && !get('rows').children.length)
console.log('PASS 16,096 properties, 260 tested classes, coverage filters and selector search')
