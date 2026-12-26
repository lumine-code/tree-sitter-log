# tree-sitter-log

Parses log files with Tree-sitter.

Fork of [Tudyx/tree-sitter-log](https://github.com/Tudyx/tree-sitter-log).

## Features

- Recognizes log levels, timestamps, numbers, and quoted strings.
- Parses timestamped Chromium records, including optional prefixes, process and thread IDs, and tick counts.
- Provides a separate SOFiSTiK output grammar for signed table values, units and footnotes.

## Building

```sh
npm ci
npm run generate
npm test
npm run build:wasm
```

## Contributing

Got ideas to make this package better, found a bug, or want to help add new features? Just drop your thoughts on GitHub. Any feedback is welcome!
