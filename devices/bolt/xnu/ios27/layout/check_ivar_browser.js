// Run the tracked browser logic with generated data in a minimal DOM.
const fs = require('node:fs')
const vm = require('node:vm')
const path = require('node:path')
const assert = require('node:assert/strict')
const template = fs.readFileSync(path.join(__dirname, 'ivar_browser.html'), 'utf8')
const html = fs.readFileSync(path.join(process.argv[2], 'ivar-browser.html'), 'utf8')
const [prefix,suffix] = template.split('__CATALOG__')
assert(html.startsWith(prefix) && html.endsWith(suffix))
const nodes = new Map()
function make() {
    return {children:[], style:{}, value:'', append(child){this.children.push(child)},
            replaceChildren(){this.children=[]}}
}
function get(id) {
    if (!nodes.has(id)) nodes.set(id, make())
    return nodes.get(id)
}
get('catalog').textContent = html.slice(prefix.length, -suffix.length)
get('cls').value = 'SBDeviceMotionVector'
const api = {document:{createElement:make, getElementById:get}}
vm.runInNewContext(suffix.split('<script>')[1].split('</script>')[0], api)
assert.equal(get('names').children.length,3050)
assert.equal(get('examples').children.length,8)
assert.equal(get('init').textContent,'Project initializer · initWithX:y:z:')
assert.deepEqual(get('rows').children.map(row=>row.children[0].textContent),[8,16,24])
let total=0
for (const option of get('names').children) {
    get('cls').value=option.value
    api.inspect()
    for (const row of get('rows').children) {
        assert.equal(row.children[4].children[0].textContent,option.value)
        total++
    }
}
assert.equal(total,18526)
get('parents').checked=true
get('examples').children[6].onclick()
get('filter').value='_sceneIDGeneration'
api.render()
assert.equal(get('rows').children.length,1)
const cells=get('rows').children[0].children
assert.equal(cells[0].textContent,24)
assert.equal(cells[4].children[0].textContent,'SBSystemUISceneController')
cells[4].children[0].onclick()
assert.equal(get('cls').value,'SBSystemUISceneController')
get('cls').value='NoSuchClass'
api.inspect()
assert.equal(get('rows').children.length,0)
console.log('PASS 3050 classes, 18526 declared fields, inherited lookup and filtering')
