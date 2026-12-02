fn main() {
    // src/scanner.c holds the external scanner of both grammars, so it is
    // compiled once; concept/src/scanner.c is a link to it.
    let files = ["src/parser.c", "src/scanner.c", "concept/src/parser.c"];
    let mut build = cc::Build::new();
    build.std("c11").include("src");
    #[cfg(target_env = "msvc")]
    build.flag("-utf-8");
    for file in files {
        build.file(file);
        println!("cargo:rerun-if-changed={file}");
    }
    build.compile("tree-sitter-gauge");
}
