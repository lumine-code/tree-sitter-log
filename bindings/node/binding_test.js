const assert = require("node:assert/strict");
const test = require("node:test");
const Parser = require("tree-sitter");

const log = require(".");

test("loads the log parser with Tree-sitter's Node-API runtime", () => {
  const parser = new Parser();
  parser.setLanguage(log);

  const { rootNode } = parser.parse("INFO Application started\n");
  assert.equal(log.name, "log");
  assert.equal(rootNode.type, "log_file");
  assert.equal(rootNode.hasError, false);
  assert.equal(rootNode.firstNamedChild.type, "log_level");
});
