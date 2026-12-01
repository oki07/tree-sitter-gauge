Lines Gauge reads and does not keep. Before the specification heading, it
drops a scenario heading and the header of a table.
## A scenario heading before the specification heading
^ title
   ^ title
   |a table header before the specification heading|
   ^ comment.gauge
    ^ comment.gauge
# Lines Gauge ignores
tags: the specification's tags
A comment line, after which Gauge takes no more tags for the specification.
tags: tags after the specification's own
^ attribute.tags
      ^ attribute.tags

## A scenario
tags: the scenario's tags
A comment line, after which Gauge takes no more tags for the scenario.
tags: tags after the scenario's own
^ attribute.tags
      ^ attribute.tags
* A step
A comment line ends the step, so the headings below are the scenario's with
or without the check lines between them.
# A second specification heading
^ title
  ^ title
A second specification heading made of an underline
===================================================
^ title
