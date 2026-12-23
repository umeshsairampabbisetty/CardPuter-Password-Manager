// Independent Node/OpenSSL check of the fixed test migration.
const fs=require("node:fs"),assert=require("node:assert/strict"),crypto=require("node:crypto");
const expected=Buffer.from('{"categories":[{"index":1,"name":"test","colorCode":"","iconPath":""}],"entries":[{"id":"","serviceName":"local","username":"tester","password":"BbZzCcMm%5@#\\"?","categoryIndex":0,"notes":"unchanged","notes2":"","notes3":"","link":"","createdAt":0,"updatedAt":0,"expiresAt":0},{"id":"","serviceName":"local","username":"tester","password":"BbZzCcMm%5@#\\"?","categoryIndex":0,"notes":"unchanged","notes2":"","notes3":"","link":"","createdAt":0,"updatedAt":0,"expiresAt":0}]}');
const json=JSON.parse(expected);
assert.equal(json.entries.length,2);
assert.deepEqual(json.entries[0],json.entries[1]);
assert.equal(json.categories.length,1);
const raw=fs.readFileSync(process.argv[2]);
assert.equal(raw.subarray(0,4).toString(),'CPV2');
assert.equal(raw.readUInt32BE(8),600000);
assert.equal(raw.readUInt32BE(100),expected.length);
assert.equal(raw.length,expected.length+120);
function open(key,iv,start,end){
 const g=crypto.createDecipheriv("aes-256-gcm",key,raw.subarray(iv,iv+12));
 g.setAAD(raw.subarray(0,start));
 g.setAuthTag(raw.subarray(end,end+16));
 return Buffer.concat([g.update(raw.subarray(start,end)),g.final()]);
}
const kek=crypto.pbkdf2Sync("Example-only-12345",raw.subarray(12,28),600000,32,"sha256");
const key=open(kek,28,40,72);
assert.deepEqual(open(key,88,104,raw.length-16),expected);
console.log("PASS  Node/OpenSSL recovered the exact 473-byte 1.1.0 JSON with both duplicates and category");
