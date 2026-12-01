# The header and separator rows of the inline table in all-tokens.spec

Each table here ends at the row a check is about, because a comment line
(which every check line is) between two rows ends a table for Gauge.

## A scenario
* A step with an inline table
   |name   |value  |
   ^ punctuation.table_border
    ^ constant.table_header
            ^ constant.table_header
                   ^ punctuation.table_border
* A step with an inline table
   |name   |value  |
   |-------|-------|
   ^ punctuation.table_border
    ^ punctuation.table_border
           ^ punctuation.table_border
