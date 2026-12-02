//! The grammars of Gauge files for [tree-sitter](https://tree-sitter.github.io/):
//! [`LANGUAGE`] for specifications (`.spec`) and [`CONCEPT_LANGUAGE`] for
//! concepts (`.cpt`).
//!
//! ```
//! let mut parser = tree_sitter::Parser::new();
//! parser.set_language(&tree_sitter_gauge::LANGUAGE.into()).unwrap();
//! let tree = parser.parse("# A specification\n", None).unwrap();
//! assert_eq!(tree.root_node().child(0).unwrap().kind(), "specification");
//! ```

use tree_sitter_language::LanguageFn;

extern "C" {
    fn tree_sitter_gauge() -> *const ();
    fn tree_sitter_gauge_concept() -> *const ();
}

/// The grammar of specifications.
pub const LANGUAGE: LanguageFn = unsafe { LanguageFn::from_raw(tree_sitter_gauge) };

/// The grammar of concepts.
pub const CONCEPT_LANGUAGE: LanguageFn = unsafe { LanguageFn::from_raw(tree_sitter_gauge_concept) };

/// The node types of specifications, as tree-sitter describes them.
pub const NODE_TYPES: &str = include_str!("../../src/node-types.json");

/// The node types of concepts.
pub const CONCEPT_NODE_TYPES: &str = include_str!("../../concept/src/node-types.json");

#[cfg(test)]
mod tests {
    fn parse(language: tree_sitter_language::LanguageFn, text: &str) -> String {
        let mut parser = tree_sitter::Parser::new();
        parser.set_language(&language.into()).unwrap();
        parser.parse(text, None).unwrap().root_node().to_sexp()
    }

    #[test]
    fn reads_a_specification() {
        assert_eq!(
            parse(super::LANGUAGE, "# A\n## B\n* c\n"),
            "(source_file (specification (spec_heading (heading_marker) (heading_text)) \
             (scenario (scenario_heading (heading_marker) (heading_text)) \
             (step (step_marker) (step_text)))))"
        );
    }

    #[test]
    fn reads_a_concept() {
        assert_eq!(
            parse(super::CONCEPT_LANGUAGE, "# A <b>\n* c <b>\n"),
            "(source_file (concept (concept_heading (heading_marker) (heading_text) \
             (dynamic_parameter)) (step (step_marker) (step_text) (dynamic_parameter))))"
        );
    }
}
