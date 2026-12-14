// Optional local check with Node. Supply the private apple-lookup directory.
// Run only the tracked template logic against a minimal DOM and local data.
const fs = require('node:fs')
const path = require('node:path')
const vm = require('node:vm')
const assert = require('node:assert/strict')
const read = file => fs.readFileSync(path.join(process.argv[2], file), 'utf8')
const template = fs.readFileSync(path.join(__dirname, 'lookup_browser.html'), 'utf8')
const [prefix, suffix] = template.split('__CATALOG__')
const page = read('lookup-browser.html')
assert(page.startsWith(prefix) && page.endsWith(suffix))

const nodes = new Map()
function element() {
    return {
        value: '', children: [],
        append(child) { this.children.push(child) },
        replaceChildren() { this.children = [] }
    }
}
function get(id) {
    if (!nodes.has(id)) nodes.set(id, element())
    return nodes.get(id)
}
get('data').textContent = page.slice(prefix.length, -suffix.length)
const context = { document: { getElementById: get, createElement: element } }
vm.runInNewContext(suffix.split('<script>')[1].split('</script>')[0], context)
assert.equal(get('names').children.length, 3050)
assert.equal(get('examples').children.length, 5)
for (const button of get('examples').children) {
    button.onclick()
    assert.equal(get('rows').children.filter(x => x.className === 'selected').length, 1)
}
get('sel').value = 'noSuchSelector'
context.trace()
assert.equal(get('title').textContent, 'No eligible method')
get('cls').value = 'NoSuchClass'
context.refresh()
assert.equal(get('title').textContent, 'Class missing from the index')

// The 24A446 names and paths have no embedded tabs or newlines. The type
// encoding may be quoted and is deliberately left out of these comparisons.
const records = read('lookup-index.tsv').trimEnd().split('\n').slice(1)
assert.equal(records.length, 95814)
let count = 0
for (const line of records) {
    const [name, side, selector, , , owner, source, , parent, parentSource] = line.split('\t')
    get('cls').value = name
    get('side').value = side
    get('sel').value = selector
    for (const [start, cls, image] of [['normal', owner, source], ['super', parent, parentSource]]) {
        get('start').value = start
        context.trace()
        const wins = get('rows').children.filter(x => x.className === 'selected')
        assert.equal(wins.length, cls ? 1 : 0)
        if (cls) {
            assert.equal(wins[0].children[1].textContent, image)
            assert.equal(wins[0].children[0].children[0].textContent.slice(2), cls + '  ' + selector)
        }
        count++
    }
}
console.log('PASS', count, 'normal and super trace comparisons')
