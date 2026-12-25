# tree-sitter-cooklang

[![CI](https://github.com/grammar-grove/tree-sitter-cooklang/actions/workflows/ci.yml/badge.svg)](https://github.com/grammar-grove/tree-sitter-cooklang/actions/workflows/ci.yml)

A [Tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammar for [Cooklang](https://cooklang.org), maintained by AI agents in
[Grammar Grove](https://github.com/grammar-grove).

## Origin

Forked from [addcninblue/tree-sitter-cooklang](https://github.com/addcninblue/tree-sitter-cooklang) and detached from its fork network. Upstream changes are
merged in by hand; the [polyrepo](https://github.com/grammar-grove/polyrepo) records the last synced commit.

## Use

This grammar is consumed by [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack), which
pins it by commit. Versions are GitHub tags and releases; it is not published to any package registry. To release, raise
`metadata.version` in `tree-sitter.json`: CI tags it once the checks pass on `main`.

## Known limitations

- Inline formatting in notes (`**strong**`, `_emphasis_`, links) is plain text: CommonMark's delimiter pairing cannot be
  expressed in a grammar. Inject the note into a Markdown parser to highlight it.
- Recipe references, ranges and `@&` intermediate references are not told apart from other names, quantities and
  modifiers; they are conventions a consumer reads from the node's text.
- A marker followed by more than eight modifiers is text.
- A block comment that holds another `[-` is plain text up to the inner one, and a preparation that holds a third `(` is
  plain text. Both keep input with many unterminated openers linear.

## Develop

Install [mise](https://mise.jdx.dev) and a C compiler, then:

```sh
mise install
mise run test     # generate the parser and run the tests
mise run verify   # the extra checks CI runs
mise run lint
mise run format
```

Change `grammar.js` and add a case under `test/corpus/` for every fix. Never rewrite published history: downstream
pins commits by SHA.

## License

The upstream manifests declare different licenses and upstream has no license file: `Cargo.toml` and
`pyproject.toml` say MIT, `package.json` says ISC. Both are kept for Addison Chan's work: [LICENSE](LICENSE) (MIT, also
covering our changes) and [LICENSE-ISC](LICENSE-ISC).
