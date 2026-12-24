# UTF-8 text core API

Utf8Text is an owning value for validated, user-visible UTF-8 text. It is
intentionally separate from the byte-oriented game String, legacy CP1251
bytes, resource identifiers, filesystem paths and UTF-16 values.

## Contract

- TryCreate accepts only well-formed UTF-8 and leaves its output unchanged
  on failure.
- Embedded U+0000 and an initial U+FEFF byte-order mark are rejected.
  An interior U+FEFF is retained as an ordinary scalar value.
- The exact input bytes are retained. No Unicode normalization or case folding
  is performed.
- All indexed operations use Unicode code points (Unicode scalar values), not
  UTF-8 byte positions. ByteOffsetForCodePoint is the explicit conversion
  between the two coordinate systems.
- Iteration yields char32_t code points. It does not segment grapheme
  clusters: combining marks, emoji modifiers and ZWJ sequences may consist of
  multiple iteration elements.
- The type has no implicit conversion to the legacy String, std::string,
  a filesystem path or UTF-16. Bytes() is the explicit read-only UTF-8 byte
  view.

## Example

    Utf8Text name;
    if (!Utf8Text::TryCreate("Капитан Ёж", name)) {
        // Reject malformed or forbidden user text.
    }

    for (char32_t codePoint : name) {
        // Process one Unicode scalar value.
    }

    std::size_t byteOffset = 0;
    if (name.ByteOffsetForCodePoint(8, byteOffset)) {
        // byteOffset is measured in UTF-8 bytes, not code points.
    }

    name.AppendCodePoint(0x1F600);
    name.PopBackCodePoint();
    name.TruncateCodePoints(5);

This API is a storage and text-coordinate primitive only. It does not alter
legacy string semantics, rendering, input handling, save formats or resource
lookup.

## StringTable catalogue lookup

The UTF-8 TSV catalogue loader keeps two parallel views of each translation:

- `StringTable::Lookup(unsigned int, String*)` remains the legacy CP1251-oriented API. For translations representable by the game's legacy code page, its bytes and historical conversion rules are unchanged.
- `StringTable::LookupUtf8(unsigned int, Utf8Text*)` returns the exact validated UTF-8 bytes from the static or dynamic TSV catalogue. It does not normalize, case-fold, replace or convert the text.

A valid UTF-8 translation that cannot be represented in CP1251 remains available in the UTF-8 view. The legacy lookup does not invent a lossy substitute for such an entry and returns `false`; callers that need the original Unicode text must use `LookupUtf8`. A failed lookup, a null output pointer, or a call against a non-TSV STBL table leaves the output unchanged.

The static/dynamic merge order, duplicate-hash rejection, key hashes, TSV schema and catalogue lookup policy are unchanged.

## UTF-8 formatting

### Literal source text

`TextFormatter::FormatUtf8Literal(std::string_view, Utf8Text*)` remains the
literal-only entry point. It strictly validates the source, rejects the token
prefix (normally `@`), hashes the exact UTF-8 source bytes with the existing
`hash = hash * 33 + byte` contract, and uses `StringTable::LookupUtf8` when a
non-English-US string table is available. A missing translation falls back to
the exact source; an empty translation is a successful result. English-US and
no-table calls do not perform a lookup.

### Tokenized source text

`TextFormatter::FormatUtf8(std::string_view, const std::vector<Utf8FormatArgument>&,
Utf8Text*)` is the typed, token-aware API. It is additive and does not call or
modify `SetText`, `AppendText`, `FormatV`, `ExpandTokens`, `Translate`,
`ResolvePlaceholders`, `OnTextFormatted`, or the legacy output buffer.

Arguments are explicit values, not C-style variadic arguments:

- `Utf8FormatArgument::Number(int)` for `TTK_NUMBER`.
- `Utf8FormatArgument::String(const Utf8Text&)` for `TTK_STRING`.
- `Utf8FormatArgument::Character(char32_t)` for `TTK_CHAR`; the value must be
  a Unicode scalar accepted by `Utf8Text::AppendCodePoint`.
- `Utf8FormatArgument::ListIndex(std::size_t)` for `TTK_LIST`.
- `Utf8FormatArgument::Name(const Utf8Text&, eNameGender, bool plural)` for
  `TTK_GENERIC`, `TTK_PERSON`, all fixed gender/plural variants, `TTK_SINGULAR`
  and `TTK_PLURAL`.

`Utf8Text` is required for string and name text. It has no implicit conversion
from legacy `String`; CP1251 bytes cannot accidentally enter the new API as
UTF-8. The format consumes exactly one typed argument for each recognized
token, in source order. Missing, extra or incorrectly typed arguments fail.

`TTK_LIST` reads the selected `TextVariable::values` entry. Its encoding is
not guessed from the bytes: `LoadTokens` carries the text file's BOM metadata
to each token. A UTF-8-BOM `text.ini` list value is strictly validated as
UTF-8. A file without that BOM uses the configured legacy code page
(`PIRATES_LEGACY_CODEPAGE=1251` or `1252`), with explicit decoding; undefined
CP1251/CP1252 bytes and embedded NUL are rejected. This supports the Russian legacy CP1251 `text.ini` and any individual
`text.ini` source that actually carries a UTF-8 BOM. The pinned English
`Assets/Pak/text.ini` is ASCII-only and has no BOM, so it follows the configured
legacy-code-page path; do not infer its encoding from the English locale.

The expansion and translation contract mirrors the existing token formatter:

- All existing token kinds are supported. `TTK_GENERIC` follows the name's
  gender and plural metadata; `TTK_PERSON` follows its gender and remains
  singular; fixed variants use their declared gender/number; `TTK_SINGULAR`
  and `TTK_PLURAL` use the name's gender with the requested number.
- `TTK_NUMBER` value `1` remains a literal `1` in the source lookup key.
  Other number values and Unicode characters get numbered placeholders;
  strings and names use their corresponding placeholder families. List values
  are expanded directly, as in the legacy algorithm.
- The visible expansion is maintained as UTF-8. Separately, the lookup key is
  assembled from the expanded legacy-codepage bytes: UTF-8 source literals are
  encoded to `PIRATES_LEGACY_CODEPAGE`, legacy list values contribute their
  original bytes, and UTF-8-BOM list values are explicitly encoded to the same
  legacy code page. Generated placeholders are ASCII in both representations.
- The lookup hash uses the exact legacy `hash = hash * 33 + byte` contract and
  is passed to `StringTable::LookupUtf8`. It is not calculated from the UTF-8
  display expansion. CP1251 key encoding preserves the real CP1251 byte mapping
  (including en/em dash bytes); the separate font-oriented dash fallback is
  not used for catalogue keys.
- If a source scalar cannot be represented in the configured legacy code page,
  no catalogue lookup is attempted. Formatting still succeeds and returns the
  expanded UTF-8 fallback, with any generated placeholders resolved.
- A missing translation falls back to the expanded source. An empty catalogue
  translation is valid and produces empty output.
- Number and string placeholders are resolved by their numbered family. Name
  placeholders follow the legacy resolver's index contract: a configured name
  token and a recognized gender suffix are syntax, while the index selects the
  stored name. Translations may therefore use a different recognized gender
  suffix for that name. Unknown token names, invalid suffix/index syntax,
  out-of-range indices and placeholder-family mismatches are rejected.
- English-US and non-English calls without a string table expand arguments
  directly and do not require a translation lookup.

The source, every UTF-8 argument, selected UTF-8 list value, decoded legacy
list value, translation and final resolved result are validated. Output is
assigned only after the entire operation succeeds, so every failure leaves the
caller's previous `Utf8Text` unchanged. An unrepresentable legacy lookup key
is a successful untranslated fallback, not an invalid UTF-8 argument.

The typed API is compiled only for `PIRATES_MODERN`. Existing legacy formatter
functions, `String`, `WideString`, screens, catalogue hashes and catalogue
schema remain unchanged. The matching/VC7.1 build does not see the new API.
### Production-linked tests

`tests/test_textformatter_utf8_tokens.py` includes the real
`TextFormat.h` (and therefore the actual `Utf8FormatArgument`,
`TextVariable`, and `TextFormatter` declarations), then extracts and compiles
the production `TextFormatter::FormatUtf8` and `StringTable::LookupUtf8`
function bodies against small engine/container test doubles. It builds and
runs both configured legacy code pages. Coverage includes the real
`strings.tsv` CP1251 row `0051D252` through `NATIONALITY[4]` and
`RANK[3]`, CP1252 undefined bytes, UTF-8-BOM list values, Ё/ё, diacritics,
non-BMP scalars, every token kind, gender/plural variants, placeholder
reordering and suffix compatibility, unrepresentable legacy keys,
missing/empty translations, malformed input, invalid placeholders and
failure atomicity. The Python test is discovered by the normal
`unittest discover` CI job and is also registered with Linux CTest.
