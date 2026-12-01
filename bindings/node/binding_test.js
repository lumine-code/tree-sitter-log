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

test("keeps the following string after a lone double quote on a CRLF line", () => {
  const parser = new Parser();
  parser.setLanguage(log);

  const { rootNode } = parser.parse('"\r\n"lorem ipsum"\r\nERROR failed\r\n');
  assert.equal(rootNode.hasError, false);
  assert.deepEqual(rootNode.namedChildren.map((node) => [node.type, node.text]), [
    ["string_literal", '"lorem ipsum"'],
    ["log_level", "ERROR"],
    ["word", "failed"],
  ]);
});

test("keeps severity tokens next to numbers and hexadecimal addresses", () => {
  const parser = new Parser();
  parser.setLanguage(log);

  const { rootNode } = parser.parse("42:ERROR abc:DEBUG fe80::a:ERROR 43-A4-19-A5-AF-C0-FATAL");
  assert.equal(rootNode.hasError, false);
  assert.deepEqual(rootNode.namedChildren.map((node) => [node.type, node.text]), [
    ["number", "42"],
    ["log_level", "ERROR"],
    ["word", "abc"],
    ["log_level", "DEBUG"],
    ["number", "fe80::a"],
    ["log_level", "ERROR"],
    ["number", "43-A4-19-A5-AF-C0"],
    ["log_level", "FATAL"],
  ]);
});
