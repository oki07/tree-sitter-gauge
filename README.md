# tree-sitter-gauge

[tree-sitter](https://tree-sitter.github.io/) grammars for
[Gauge](https://gauge.org/) files:

- `gauge`, in this directory: specifications (`.spec`);
- `gauge_concept`, in `concept/`: concepts (`.cpt`).

Gauge reads both kinds of file with the same lexer and groups the lines
differently, so the concept grammar extends the specification grammar
(`concept/grammar.js` requires `grammar.js`) and both use the same external
scanner: `concept/src/scanner.c` is a symbolic link to `src/scanner.c`,
which holds the entry points of both. It is a link rather than an
`#include` because Zed rebuilds a grammar only when its `src/parser.c` or
`src/scanner.c` is newer than the build, and a link carries the time of the
file it points to.

The generated parsers in `src/` and `concept/src/` are committed: editors
such as Zed build a grammar from its `src/parser.c` and `src/scanner.c` at a
pinned revision and do not run the generator.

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

A step's parameters are `static_parameter` (`"text"`) and
`dynamic_parameter` (`<name>`) nodes, which run to the closing delimiter or
to the end of the line. Their delimiters are anonymous nodes (`"`, `<`,
`>`), so a brackets query can pair them; the text between them is no node.

A heading's `#` or `##` is a `heading_marker` node, apart from the
indentation before it, and its text a `heading_text` node, so an outline can
show the heading as it is written. A heading made by an underline has no
marker; its underline is an `underline` node.

### Concepts

Gauge's concept parser groups the same lines into concepts:

- `concept`: from a `concept_heading` (a `#` heading, or a line underlined
  with `=`) to the next one after a step. A heading before the concept's
  first step is skipped (`ignored_heading`), and the steps after it are the
  open concept's;
- `step`, with its `table` when one belongs to it: a table belongs to the
  step right above it, across blank lines and scenario headings.

Tags, `table:` and `___` lines are comments, and a scenario heading is an
`ignored_heading`. A step before the first concept heading is an
`ignored_step`, and a table that belongs to no step is an `ignored_table`
(a row of one is an `ignored_table_row`). Gauge reads a concept heading as
a step, so its parameters are `static_parameter` and `dynamic_parameter`
nodes.

## Highlighting

`queries/highlights.scm` and `concept/queries/highlights.scm` give each
kind of token its own capture. The first part of a capture is the colour it
takes (`title`, `comment`, `string`, `constant`, `attribute`,
`punctuation`), the rest names the token, or for a comment names Gauge,
so that a theme can colour each one without touching other languages:

| Capture | Token |
| --- | --- |
| `title.specification` | specification heading |
| `title.concept` | concept heading |
| `title.scenario` | scenario heading |
| `title` | a heading Gauge ignores |
| `title.teardown` | `___` |
| `comment.gauge` | comment line, and a table Gauge reads as comments or drops |
| `punctuation.list_marker.step` | the `*` of a step |
| `text.step` | step text |
| `string.parameter` | `"static"` parameter, and a `"""` parameter |
| `constant.parameter` | `<dynamic>` parameter, also in a table cell and a concept heading |
| `attribute.tags` | tags line |
| `attribute.external_table` | `table:` line |
| `constant.table_header` | table header cell |
| `string.table_cell` | table cell |
| `punctuation.table_border` | `\|` and the `---` row |

## Working on the grammar

Requires the tree-sitter CLI.

```sh
# after every change to grammar.js or concept/grammar.js; commit src/ with it
tree-sitter generate && (cd concept && tree-sitter generate)
tree-sitter test                  # test/corpus, and test/highlight for both grammars
(cd concept && tree-sitter test)  # concept/test/corpus
```

The grammars are also a Rust crate, `tree-sitter-gauge`
(`bindings/rust/`), with `LANGUAGE` for specifications and
`CONCEPT_LANGUAGE` for concepts; `cargo test` checks that both load. It
builds the committed `src/` and `concept/src/`, so it needs no generator.

`test/highlight` holds the highlight tests of both grammars: `tree-sitter
test` picks the grammar by the file type, as `tree-sitter.json` says. A
highlight test marks a capture with a comment line under the line it is
about. A comment line ends a table for Gauge, so the rows of a table that
are not its last are checked in `test/highlight/table-rows.spec` and
`table-rows.cpt`.

## License

MIT; see [LICENSE](LICENSE).
