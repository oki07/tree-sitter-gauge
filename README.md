# tree-sitter-gauge

A [tree-sitter](https://tree-sitter.github.io/) grammar for
[Gauge](https://gauge.org/) specification (`.spec`) and concept (`.cpt`)
files.

The generated parser in `src/` is committed: editors such as Zed build the
grammar from `src/parser.c` at a pinned revision and do not run the
generator.

## Working on the grammar

Requires the tree-sitter CLI.

```sh
tree-sitter generate   # after every change to grammar.js; commit src/ with it
tree-sitter test       # the cases in test/corpus
```
