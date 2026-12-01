# A step with a multi-line parameter

A check line inside the parameter would be part of its text, so the
checks are on its closing line.

## A scenario
* A step with
"""
The text of the parameter,
over two lines
"""
^ string.parameter
  ^ string.parameter
