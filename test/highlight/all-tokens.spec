A comment before the specification heading.
^ comment.gauge

# Every token kind a specification can hold
^ title.specification
  ^ title.specification

A comment line with * after other text, # after other text and | after other text.
^ comment.gauge
                    ^ comment.gauge
                                        ^ comment.gauge
                                                               ^ comment.gauge
Tags: syntax, highlighting
^ attribute.tags
      ^ attribute.tags
table: data.csv
^ attribute.external_table

* A context step with "a static parameter" and <name>, a column of the data table
^ punctuation.list_marker.step
  ^ text.step
  ^ !comment.gauge
                      ^ string.parameter
                                               ^ constant.parameter
                                                    ^ constant.parameter
                                                     ^ text.step
* A context step whose parameter holds an escaped quote "say \"hello\" twice"

                                                             ^ string.parameter
                                                                       ^ string.parameter
## A scenario with a heading made of hashes
^ title.scenario
tags :scenario-tag,  another tag
^ attribute.tags

* A step with "quotes", <value> and an emoji "🚀 → done"
              ^ string.parameter
                        ^ constant.parameter
                               ^ text.step
                                                ^ string.parameter
                                                  ^ string.parameter
* A step with an inline table
   |name   |value  |
   |-------|-------|
   |first  |1      |
   |<name> |<value>|
   ^ punctuation.table_border
    ^ constant.parameter
            ^ constant.parameter
                   ^ punctuation.table_border
A comment line between two steps.
^ comment.gauge
* A step that ends the scenario

  ^ text.step
A scenario with an underlined heading
-------------------------------------
^ title.scenario

* A step under the underlined heading
     |header one|header two|
     |----------|----------|
     |cell      |<cell>    |
     ^ punctuation.table_border
      ^ string.table_cell
                 ^ constant.parameter

___
^ title.teardown
A comment inside the teardown.
^ comment.gauge
* A teardown step with "a static parameter"
^ punctuation.list_marker.step
                       ^ string.parameter
