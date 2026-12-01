# tree-sitter-gauge

A [tree-sitter](https://tree-sitter.github.io/) grammar for
[Gauge](https://gauge.org/) specification (`.spec`) and concept (`.cpt`)
files.

The generated parser in `src/` is committed: editors such as Zed build the
grammar from `src/parser.c` and `src/scanner.c` at a pinned revision and do
not run the generator.

## What it reads

The grammar reads a file as Gauge does. What a line is depends on the lines
before it (a line of `=` or `-` under a comment makes that comment a heading,
a table row is a header unless a table is open, a tags line ending in a
comma takes the next line), so the external scanner in `src/scanner.c` gives
every line a token after Gauge's own lexer. The grammar groups the lines:

- `specification`: from the specification heading to the end of the file;
- `scenario`: from its heading to the next scenario or teardown;
- `teardown`: from `___` on;
- `step`, with its `table` when one belongs to it; a table of the
  specification or a scenario is a `data_table`.

Lines Gauge reads but does not keep are named `ignored_heading`,
`ignored_step`, `ignored_tags` and `ignored_table`, and table rows it reads
as comments are `comment` nodes: a second specification heading, a step or
a scenario before the specification heading, tags after the first of the
specification or a scenario, and a table where a data table is already
defined. A `table:` line is an `external_table`.

## Highlighting

`queries/highlights.scm` gives each kind of token its own capture. The first
part of a capture is the colour it takes (`title`, `comment`, `string`,
`constant`, `attribute`, `punctuation`), the rest names the token:

| Capture | Token |
| --- | --- |
| `title.specification` | specification heading |
| `title.scenario` | scenario heading |
| `title` | a heading Gauge ignores |
| `title.teardown` | `___` |
| `comment` | comment line |
| `punctuation.list_marker.step` | the `*` of a step |
| `text.step` | step text |
| `string.parameter` | `"static"` parameter, and a `"""` parameter |
| `constant.parameter` | `<dynamic>` parameter, also in a table cell |
| `attribute.tags` | tags line |
| `attribute.external_table` | `table:` line |
| `constant.table_header` | table header cell |
| `string.table_cell` | table cell |
| `punctuation.table_border` | `\|` and the `---` row |

## Working on the grammar

Requires the tree-sitter CLI.

```sh
tree-sitter generate   # after every change to grammar.js; commit src/ with it
tree-sitter test       # test/corpus (trees) and test/highlight (captures)
```

A highlight test marks a capture with a comment line under the line it is
about. A comment line ends a table for Gauge, so the rows of a table that
are not its last are checked in `test/highlight/table-rows.spec`.
