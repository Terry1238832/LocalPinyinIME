'use strict';
// The interface tests' data folder: one per suite, kept between runs and
// emptied at the start of each, except Chromium's "Local State". A Chromium
// profile made from scratch checks whether the Windows password is empty,
// which Windows records as a failed sign-in (enough of them in a row lock
// the account): every run finds the profile state it made before instead.
const fs = require('node:fs');
const path = require('node:path');

const MARK = '.localpinyin-test-data';

function prepareTestData(folder) {
  const marked = fs.existsSync(path.join(folder, MARK));
  if (fs.existsSync(folder) && fs.readdirSync(folder).length && !marked)
    throw new Error(`${folder} holds data this suite did not make; choose an empty --data folder.`);
  const localState = path.join(folder, 'LocalPinyinIME', 'desktop', 'Local State');
  let kept = fs.existsSync(localState) ? fs.readFileSync(localState) : null;
  if (!kept) {
    // A profile this account has used already answers the password check.
    const used = path.join(process.env.LOCALAPPDATA || '', 'LocalPinyinIME', 'desktop', 'Local State');
    if (process.env.LOCALAPPDATA && fs.existsSync(used)) kept = fs.readFileSync(used);
  }
  fs.rmSync(folder, { recursive: true, force: true });
  fs.mkdirSync(path.dirname(localState), { recursive: true });
  fs.writeFileSync(path.join(folder, MARK), 'Emptied by the settings app tests before each run.\n');
  if (kept) fs.writeFileSync(localState, kept);
  return folder;
}

module.exports = { prepareTestData };
