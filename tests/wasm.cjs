const assert = require('node:assert/strict');
const createLbx = require(process.argv[2]);

async function test() {
  const lbx = await createLbx();
  const file = 'café.lbx';
  const source = 'return <A/>;';
  assert.deepEqual(lbx.check(source, file, 'core'), []);
  assert.match(lbx.compile(source, file, 'core').code, /A\(/);
  const errors = lbx.check('return <1/>;\nreturn <B></C>;', file, 'core');
  assert.equal(errors.length, 2);
  assert.equal(errors[0].file, file);
  assert.match(errors[0].code, /^LBX/);
  assert.deepEqual(lbx.compile('return <1/>;', file, 'core').error, errors[0]);
  assert.ok(lbx.check('return <Label bind:unknown={x}/>;', file, 'ladybyte').length);
  assert.throws(() => lbx.check(source, file, 'unknown'), TypeError);
  assert.deepEqual(lbx.check(source, file, 'core'), []);
}

test().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
