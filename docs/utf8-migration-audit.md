# UTF-8 Migration Audit

**Status:** living migration record; current implementation status and next work packages are maintained in §20  
**Last updated:** 2026-12-25  
**Current main at this update:** `3633002de7babedabe6c00bdb3363a232d1f5a2e`  
**Historical source-audit baseline:** `c0a4d94c4c967ed23c275f7974c677265fa2eb77`  
**Latest shared audit baseline:** `448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6`  
**Resources repository baseline used by the font and text-file audits:** `9670b872380232611887a65837e1841314b07fe7`

This document preserves the original source audits and their evidence while distinguishing historical findings from code merged since those audits. Section 20 is the current status ledger. Earlier audit baselines and recommendations remain useful as historical evidence, but must not be read as a description of the current runtime without checking §20.

## 1. Repository and migration state

> **Historical snapshot:** this section describes the repository at the early UTF-8-foundation stage, before PRs #84–#101. Its consumer counts, font/input status and implementation summary are not current; use §20 for the current state.

The project was not yet using UTF-8 as its general runtime string representation.

Current foundations merged into `main`:

| Change | Result | Commit |
|---|---|---|
| PR #77 — UTF-8 primitives | Strict UTF-8 scalar decode/encode, validation, code-point count and code-point-index-to-byte-offset helpers | `6fb02e6e843e414ecddf2c22c18c4346ba6a7573` |
| PR #78 — CP1251 compatibility | Explicit Unicode-code-point-to-CP1251 byte mapping, preserving legacy Ё/ё and dash normalization rules | `448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6` |
| PR #79 — StringTable integration | Reuses the shared UTF-8 decoder before converting catalogue text to legacy CP1251 runtime bytes | `2652aafb86fd52621cdc445b8f03fa15b1489471` |

PRs #77, #78 and #79 were squash-merged. PR #79 changes `StringTable` only; it does not migrate `String`, `WideString`, fonts, input, saves, or other runtime consumers.

**Current conceptual model:**
- Localization catalogues are UTF-8 source data.
- The current catalogue import path converts supported text into the legacy narrow-string representation.
- `String` remains byte-oriented; for Russian runtime text this is currently CP1251-oriented.
- Existing bitmap fonts and multiple UI/text paths assume one byte per glyph.
- UTF-8 primitives are available, but most existing text consumers have not been migrated.

## 2. String and encoding foundations

### 2.1. `String` and `WideString`

Source: `src/core/String.h`, `src/core/String.cpp`.

Verified on audit baseline `448b6a9`:
- `String` is `BasicString<char>`; `WideString` is `BasicString<wchar_t>`.
- A string allocation has a preceding `{capacity, length}` header and a NUL-terminated character buffer.
- `String::Length()` returns the stored narrow-element count, which is a byte count for `String`, not a Unicode code-point count.
- Generic slicing/indexing/copy operations work in stored elements. For narrow `String`, those are bytes.
- The project uses a 16-bit `wchar_t` ABI on Linux builds (`-fshort-wchar` is part of the existing build configuration); `WideString` therefore represents UTF-16 code units there, not a guaranteed one-unit-per-scalar Unicode string.
- Narrow/wide conversions use `%S` formatting and the CRT/winshim conversion behavior. They are not a UTF-8 conversion contract.

Useful source locations:
- `src/core/String.h:11-27` — storage header and NUL-termination contract.
- `src/core/String.h:66` — stored-element `Length()`.
- `src/core/String.h:247-259` — strlen/wcslen and aliases.
- `src/core/String.cpp:774-781` — `String::AssignWide`.
- `src/core/String.cpp:1087-1094` — `WideString::AssignNarrow`.

### 2.2. UTF-8 and CP1251 helpers

Merged source:
- `src/core/Utf8.h`, `src/core/Utf8.cpp`
- `src/core/Cp1251.h`

UTF-8 helpers are strict: malformed, truncated, overlong, surrogate, and out-of-range sequences are rejected. They operate on Unicode scalar values and expose byte offsets separately from code-point counts.

**Important boundary warning:** `Cp1251::EncodeCodePoint` is not a lossless persistence conversion. Its existing compatibility behavior folds Ё/ё to Е/е and selected dash characters to ASCII hyphen, and rejects unsupported scalars. This is appropriate only where those legacy catalogue/font compatibility rules are explicitly required. Do not reuse it for user names or save data where exact spelling must survive.

PR #79 now routes the StringTable UTF-8 import through `Utf8::DecodeNext` and then the compatibility CP1251 mapping. The runtime catalogue representation remains legacy narrow bytes.

## 3. Font and rendering audit

**Agent report baseline:** main commit `f5c5e451829d5e03be512a3a3f4a9cc7132b8471`; resources commit `9670b872380232611887a65837e1841314b07fe7`. These findings are useful but must be checked against the current main before implementation.

Reported findings:
- The actual wrapping implementation is in `src/core/TextWrap.cpp`; `WrapText` is in `src/ui/FFont.cpp`.
- Existing `.fnt` binary layout is unversioned: a count, 16-bit character identifiers, dimensions/line-height fields, then glyph records. The audited size formula was `40 + 26*n`.
- Existing glyph identifiers fit the legacy byte-oriented scheme. Current fonts cover Russian Cyrillic letters but omit Ё/ё as individual glyphs, European diacritics, and some punctuation.
- Rendering and layout functions such as `BuildFontText`, `MeasureText`, `WrapText`, `CountGlyphs`, and `VisibleCharacters` are byte-oriented.
- A Unicode-aware mapping alone is insufficient if iteration, measuring, wrapping, truncation, markup, and glyph lookup still operate on bytes.
- The agent recommended a code-point-keyed glyph map and a versioned new font format while retaining the old loader. Initial support should use precomposed glyphs; combining-mark positioning and complex shaping are separate work.

Migration implications:
1. Do not switch rendering to UTF-8 merely by changing glyph identifiers.
2. Keep the existing font loader for existing assets.
3. Define initial glyph coverage explicitly (Cyrillic including Ё/ё, Latin with European diacritics, typographic punctuation).
4. Treat full Unicode scalar handling as an architecture requirement, not a promise that every script will render correctly without shaping support.

**Revalidation needed:** repeat the audit against current main and confirm the exact set of shipped font resources before changing the format.

## 4. Text input audit

**Agent report baseline:** `f5c5e451829d5e03be512a3a3f4a9cc7132b8471`. Some source findings were later discussed against `448b6a9`, but the complete audit must be revalidated against current main.

Reported findings:
- The active player/ship name input path is in `src/menu/NewGame.cpp`, functions `EnterPlayerName` and `EnterShipName`.
- It consumes `g_lastCharTyped` into `String`, and uses narrow-string length/append/delete operations. Those operations currently assume byte-oriented characters.
- The SDL3 `SDL_EVENT_TEXT_INPUT` path in `src/platform/SdlHost.cpp` was reported to decode only two-byte UTF-8 sequences and replace/reject longer sequences; Cyrillic input was consequently lost.
- `SDL_EVENT_TEXT_EDITING` / IME composition was reported as unhandled.
- The Windows path uses `WM_CHAR`; the actual ANSI/code-page behavior must be traced rather than assuming it is always CP1251.
- `FxEditBox` and `NameKeyboard` were reported as unused/dead for the active name-entry flow; do not migrate them instead of the real `NewGame.cpp` path without confirming new call sites.

Migration implications:
1. Separate physical key events from committed text input.
2. Handle UTF-8 text input and IME composition explicitly on SDL.
3. Store/edit text by an appropriate Unicode-aware unit; code points may still be insufficient for user-perceived grapheme editing.
4. Keep keyboard navigation and control keys independent from inserted text.

**Revalidation needed:** inspect `SdlHost.cpp`, `Input.cpp`, and `NewGame.cpp` at current main; confirm whether the reported SDL behavior is still present.

## 5. Save-game and binary serialization audit

**Agent report baseline:** `448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6`. The most important findings below were spot-checked against the exact source at that commit.

### 5.1. Save-game strings

Source: `src/game/SaveGame.cpp`, `src/game/SaveGame.h`.

Verified:
- `LoadOrSaveStrings` writes an `int` length followed by exactly that many bytes from `String::m_chars`, then two integer metadata fields (`gender`, `plural`). No NUL terminator is written.
- The stored length is `String::Length()`, hence bytes for narrow strings.
- On read, the payload is copied into a `String` buffer and then assigned through its NUL-terminated pointer. Embedded NUL in a payload therefore truncates the effective string.
- The save header stores description length plus description bytes, player position, and `SAVE_FORMAT_MARKER = 100`. The loader treats a different first word as the old format.
- Save description length is capped at 4095 bytes. The player name is parsed from the description using `|` as a delimiter.
- The save code explicitly documents that saves should remain loadable by the original game.

Important source locations:
- `src/game/SaveGame.cpp:283-320` — `LoadOrSaveStrings`.
- `src/game/SaveGame.cpp:426-475` — save header and write path.
- `src/game/SaveGame.cpp:479-536` — load header and old-format detection.
- `src/game/SaveGame.h:14-18` — old/new save format marker.

String-bearing save fields include city names, player ship names, and the player name in the save description. The iron-man save name is stored in a fixed-size 64-byte buffer in the P64X extension.

### 5.2. Existing layout quirks that must not be casually fixed

Reported and source-checked:
- `g_elapsedGameTicks` is serialized twice in the current layout.
- `LoadOrSaveChampions` loops `count` times and calls `LoadOrSaveStrings(names, count)` each time. That creates a repeated whole-array layout; changing it would break existing champions files.
- P64X is an extension with chunks `(tag, byte count, payload)`; unknown chunks are skipped by the loader.
- The iron-man fight chunk is expected to be the last chunk before the END marker. `PatchIronManFightInSave` patches it positionally from the end of the file.
- The iron-man name is a fixed-size 64-byte buffer serialized as raw bytes. The current generator accepts only ASCII letters/digits and replaces every other input byte with `_`; therefore the current value is ASCII, and forced NUL termination does not currently split UTF-8. Preserve this distinction if the generator is ever changed.
- Save names also form filesystem paths, so changing their bytes affects filenames.

### 5.3. FxText and NiStream

Source:
- `src/ui/FxText.cpp`
- `src/ui/FxWidgetBase.cpp`
- `third_party/gamebryo-1.2.2/source/CoreLibs/NiMain/NiStream.cpp`
- `third_party/gamebryo-1.2.2/source/CoreLibs/NiMain/NiStream.inl`

Verified:
- `FxText::SaveBinary` writes a float version, font path length and bytes, text length and raw `m_text` bytes, then flags.
- `FxText::LoadBinary` reads the version but does not check it. It reads a font path into a 512-byte stack buffer without checking the incoming length against that capacity.
- `NiStream::SaveCString` writes a length and raw bytes from a NUL-terminated `char*`; `LoadCString` reads bytes and appends NUL. The string format contains no encoding marker.
- `FxWidget::SaveBinary` writes `m_kfmPath` as a fixed-size buffer.
- The NiStream string helpers are used for engine strings/identifiers as well as object-related data. Do **not** globally convert every NiStream CString to CP1251 or UTF-8 without classifying the field.

The actual presence of serialized `FxText` objects in shipped NIF assets was not established by the audit. Runtime save-call reachability was also not fully established.

### 5.4. File I/O and byte order

Verified from `src/core/FileStream.cpp`:
- `FileStream::Read/Write` and the buffered stream copy raw bytes; they do not decode or encode text.
- The narrow path route uses ANSI Win32 APIs such as `CreateFileA`; `OpenWide` formats a wide path into a narrow buffer through `%S`.
- Therefore UTF-8 file contents and UTF-8 filesystem paths are separate migration concerns.

Resolved by the current-main serialization revalidation in §18:
- The active NiBinaryLoadSave.h reads and writes native type memory directly. No endian conversion is performed; Windows x86 and Linux x86-64 currently agree because both targets are little-endian. This is a platform property, not an explicit little-endian file contract.
- FileStream remains a raw-byte I/O layer. Its short-read/error behavior should be characterized separately where a caller relies on it.

### 5.5. Network

The serialization audit reported no active game networking implementation in the searched source paths and no Steam rich-presence text transmission. This was not a complete inspection of every third-party or winshim stub, so the safe statement is: **no active game text protocol was identified in the audited source**, not that every possible networking-related symbol is absent.

## 6. Other reported risks and recommendations

- `String::Encrypt/Decrypt` is a reversible byte-wise +1/-1 transform used by `IniFile` for `.pse` files: `IniFile::Load` prefers a sibling `.pse`, decrypts each line into a temporary file and parses it; `IniFile::Save(..., encrypt=true)` writes the `.pse` form. It is not an encoding conversion or cryptographic protection.
- The asset-name hash/CRC path may depend on CP1251 bytes and ASCII case normalization. This must be audited before changing bytes used as resource lookup keys.
- Do not use the catalogue CP1251 compatibility encoder for user-entered names or save-game text because it is intentionally lossy.
- Do not add heuristic encoding detection to persisted formats. Use explicit known format/version boundaries.
- Keep old save and resource formats byte-compatible unless there is an explicit new format/version.
- Separate text payload encodings from resource identifiers, paths, internal keys, and binary structure fields.

Potential hardening issues found incidentally (separate from UTF-8 migration):
- `FxText::LoadBinary` trusts the serialized font-path length when writing into `char fontPath[512]`.
- `LoadOrSaveStrings` trusts a serialized length when requesting a buffer/read; a corrupted file can request an unreasonable allocation. Add appropriate validation in a separate hardening task, with compatibility constraints understood first.

## 7. Provisional migration constraints

These are constraints inferred from the received audits, not a final implementation plan.

1. **Do not change `String` representation yet.** The active runtime has multiple byte-oriented consumers.
2. Keep existing UTF-8 primitives as shared low-level utilities.
3. Keep UTF-8 catalogue input separate from the current lossy CP1251 compatibility adapter.
4. Do not globally convert every `char*`, NiStream CString, resource path, or hash key.
5. Define explicit adapters for each classified boundary: user-visible text, legacy save fields, font glyph lookup, filesystem paths, asset identifiers, and engine object names.
6. Existing save files and shipped binary resources must remain readable. New encodings require explicit versioning or new fields/chunks.
7. For persisted user names, use a lossless conversion policy; do not fold Ё/ё or punctuation.
8. Build golden-master byte fixtures before touching any existing binary layout.
9. Migrate one consumer group at a time and test each boundary independently.

## 8. Outstanding audits and verification work

> **Historical snapshot:** the statuses below were recorded against the `c0a4d94` audit baseline before PRs #84–#101. Some listed implementation work has since landed. See §20 for current implementation status and remaining work.

| Area | Status at the historical baseline | Follow-up identified at that time |
|---|---|---|
| Font/render pipeline | Revalidated on `c0a4d94`; report received and recorded in §15 | UTF-8 rendering remains blocked by byte iteration, legacy font assets, missing Ё/ё, and layout/truncation contracts; implementation remains pending |
| Text input | Revalidated on `c0a4d94`; report received and recorded in §15 | UTF-8 input remains blocked by SDL decoding, ANSI Windows input, byte-based NewGame editing, and ASCII-only gamepad NamePicker |
| Save-game / binary serialization | Current-main source revalidation recorded in §18; no new runtime tests | Preserve legacy layouts; P64X is the save extension point, but old-loader oracle, real `champ.ion` fixtures, and shipped NIF/FxText reachability remain open |
| Text-file encoding/import | Revalidated on `c0a4d94`; report received and recorded in §16 | The pinned English `Assets/lang0` text/INI resources are UTF-16 LE with BOM, not UTF-8; `TextFileStream` selects its wide path. Keep the existing reader until a resource-specific migration is explicitly planned |
| String/WideString API semantics | Revalidated on `c0a4d94`; report received and recorded in §16 | Byte-oriented `String`, UTF-16-code-unit `WideString`, legacy CRT conversion and unsafe formatter sizing are confirmed; hardening is separate from UTF-8 API design |
| Localization system | Runtime-path revalidation and exact TSV count/hash checks on `c0a4d94` recorded in §17; no fresh test run | Source-less row recovery, full call-site/overlay validation, and cross-platform hash signedness remain open |
| Cross-audit migration plan | Drafted in §14 from all six received reports | Revalidate older-baseline findings and settle the design decisions in §14.8 before implementation |

## 9. Sources and relevant merged changes

- [PR #77 — UTF-8 primitives](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/77)
- [PR #78 — CP1251 compatibility](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/78)
- [PR #79 — shared decoder in StringTable](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/79)
- [Main commit when PR #80 was merged](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/c0a4d94c4c967ed23c275f7974c677265fa2eb77)
- [Serialization audit baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6)
- [Font audit code baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/f5c5e451829d5e03be512a3a3f4a9cc7132b8471)

## 10. Update rules

When a new audit arrives:
1. Record its exact main/resources commit baselines.
2. Separate verified source facts from agent interpretation and recommendations.
3. Revalidate older-baseline findings against current main before treating them as current facts.
4. Add high-impact findings to the relevant section and update the status table.
5. Record any superseded conclusions instead of silently deleting them.
6. Preserve historical source findings in their original sections; record current implementation decisions, completed migrations and active work packages in §20. Update the ledger when implementation changes, rather than silently rewriting historical evidence.


## 11. Localization system and translation compatibility audit

**Agent report received:** 2026-12-23  
**Main repository baseline:** `448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6`  
**Resources repository baseline:** `9670b872380232611887a65837e1841314b07fe7`  
**Submodule relation:** the `resources` gitlink in the main repository baseline points exactly to the resources commit above.  
**Audit mode:** read-only; no source, test, or resource changes were made.

The following records the findings delivered by the agent. They are attributed to that baseline and are not automatically claims about later code. The agent noted that the audit task text it received was truncated in the middle of its original section 4; the delivered report nevertheless covers localization architecture, catalogue inventory, formatting/token behavior, hash-key context, validation, and migration implications. Requirements not visible in the received brief must not be assumed to have been exhaustively audited.

### 11.1. Actual language/resource inventory

The code declares 11 language IDs:

| Language | ID |
|---|---:|
| Dutch | 4 |
| English US | 6 |
| English UK | 7 |
| English Canada | 9 |
| French | 13 |
| German | 17 |
| Italian | 23 |
| Russian | 25 |
| Portuguese | 30 |
| Brazilian Portuguese | 31 |
| Spanish | 36 |

The enum and `localization/README.md` describe the language scheme, not proof that all translations are shipped. In the audited main-repository tree, the only actual localization directory is `localization/ru`. The resources repository contains the English source assets under `Assets/lang0`. The loose resource tree contains `Assets/lang0/str_enc.str` (428 bytes), reported to contain five Canadian-English entries. A later scan of all nine `AssetManifests/Pak0..Pak8.json` manifests (15,105 entries in total) found no `.str` entries. This rules out `.str` files listed in those pinned package manifests, but does not establish what may exist in users' external installations.

Actual audited situation:
- English US (ID 6) is the source language; source strings are embedded in code and no separate runtime translation table is required.
- Russian (ID 25) is the only full localized overlay in the audited repository tree.
- English Canada (ID 9) has a small dialect table, not a complete language catalogue.
- The other declared languages have IDs/documentation entries, but no corresponding language overlay or full `.STR` catalogue was found in the two audited repositories.

The main language enum is in `src/core/TextFormat.h`; the declared folder scheme is in `localization/README.md`.

### 11.2. Localization architecture

Localization is composed of multiple mechanisms, not one uniform catalogue:

| Subsystem | Source/resource | Role |
|---|---|---|
| Code-embedded strings | `strings.tsv` | Translations for strings passed through `g_textFormatter` |
| Dynamic strings | `strings-dynamic.tsv` | Translations for strings formed after localized `text.ini` values have been expanded |
| Runtime tokens | `text.ini` | Token names, argument types, and variant values |
| Legacy string table | `.STR` | Indexed legacy translation format |
| Loose-file overlay | `localization/<tag>/` | Replaces selected original game resources |
| Timed subtitles | `piratesopening*_enu.txt` | Intro-video subtitle records |
| Name lists | City/ship/pirate names and related files | Localized names and name data |
| Long text | `opedia_<lang>.txt`, `Credits_<lang>.txt` | Pirateopedia and credits |
| Pedia presentation assets | Language-suffixed assets | Localized helper images/assets |

The architectural center is the global `PiratesTextFormatter g_textFormatter`, defined in `src/core/TextFormat.cpp`. Important files are `src/core/TextFormat.h/.cpp` and `src/core/StringTable.h/.cpp`.

#### Language selection

The report traces selection through `TextFormatter::SelectDefaultLanguage()`, called from `InitEngine()` in `src/platform/WinMain.cpp` after the base asset index has been created.

Reported selection sequence:
1. Create the base `AssetIndex` for `resources/Assets`.
2. Read the system language.
3. Map it to a game language ID.
4. Mount the corresponding language loose-file overlay, when present.
5. Check for the translation table/locale resources.
6. Call `SetLanguage()`.
7. Load token definitions from `text.ini`.

Windows uses `GetUserDefaultLangID()`. On Linux, the shim checks `LC_ALL`, then `LC_MESSAGES`, then `LANG`, defaulting to `en_US` when unset. The report notes that the shim recognizes additional locales such as Japanese, Korean, Chinese, Traditional Chinese and Polish, while the game's language-selection switch has no matching branches for them; the game therefore falls back to English US.

No general `Language` setting was found in the game's `Config.ini`, and the Options menu has no general language selector. The separate `Canuck` flag relates to Canadian-English behavior, not arbitrary language selection. Language is selected at startup; changing the system locale and restarting is the normal route described by the audit.

#### Overlay precedence

The reported `AssetIndex` behavior searches additional mounted indexes from newest to oldest, then searches the base index. Thus a localized overlay can replace a subset of resources while missing files fall through to the original English assets.

This permits an incomplete overlay without requiring a full copy of every original resource. It also means overlay order is part of the localization contract and must not be changed casually.

#### Runtime table loading and missing-translation behavior

Two translation-table mechanisms coexist:
- UTF-8 TSV catalogues are read eagerly into the runtime lookup map. Loading `strings.tsv` also loads `strings-dynamic.tsv` into the same map.
- Legacy `.STR` data uses a separate indexed/lazy path with cached record loading.

For an absent hash entry, the reported `TextFormatter::Translate()` behavior keeps the input string after token expansion. It does not search another language catalogue. If the table cannot be opened, translation is disabled and original strings remain usable.

Because localized `text.ini` values may already have been expanded, an untranslated sentence can combine original English wording with Russian token values. This is a consequence of the current formatting order, not a secondary-language fallback mechanism.

### 11.3. TSV catalogue inventory and statistics

The agent parsed quoted, tab-separated, and multiline fields rather than treating physical lines as individual records.

| File | Records | Unique keys | Empty translations |
|---|---:|---:|---:|
| `strings.tsv` | 18,397 | 18,397 hash keys | 0 |
| `strings-dynamic.tsv` | 6,843 | 6,843 hash keys | 0 |
| `catalogue.tsv` | 662 | 662 composite `resource + key` pairs | 0 |

The two runtime hash catalogues contain 25,240 unique keys in total, with no overlap between static and dynamic files and no duplicate hashes reported.

`catalogue.tsv` is a different mechanism: it is used to generate translations for separate resources, not for direct runtime hash lookup.

| Resource in `catalogue.tsv` | Records |
|---|---:|
| `text.ini` | 636 |
| `piratesopening1_enu.txt` | 17 |
| `piratesopening2_enu.txt` | 9 |
| **Total** | **662** |

#### Static `strings.tsv`

Header fields: `hash`, `source`, `translation`, `source_encoding`.

| Property | Count |
|---|---:|
| Total records | 18,397 |
| Non-empty `source` | 5,545 |
| Missing `source` | 12,852 |
| `source_encoding=cp1251` | 5,211 |
| `source_encoding=cp1252` | 334 |
| Empty translations | 0 |
| Duplicate hashes | 0 |

There is one record whose translation consists only of a newline/whitespace. It is not an empty TSV field and should not be automatically treated as an invalid empty translation. Nine records have identical source and translation; examples include interface labels such as `Ctrl` and `Shift`, which may intentionally remain unchanged. A current-main reparse of the exact catalogue blobs confirmed these counts and all source/hash pairs; see §17.5.

**Important limitation:** 12,852 static translations lack their source phrase. For those rows, automatic tooling cannot verify semantic correctness, original placeholder counts, source/hash consistency, or whether the translation still corresponds to the current game string.

#### Dynamic `strings-dynamic.tsv`

| Property | Count |
|---|---:|
| Total records | 6,843 |
| Records with `source` | 6,843 |
| `source_encoding=cp1251` | 6,819 |
| `source_encoding=cp1252` | 24 |
| Empty translations | 0 |
| Duplicate hashes | 0 |

Dynamic source phrases may already contain localized token expansions. For example, an English sentence template can contain a Russian city-type value after `__VAR` expansion. Therefore this catalogue is not a redundant copy of ordinary English source phrases; it describes expanded strings created at runtime.

#### `text.ini` structure

The source and Russian overlay were reported to have the same structural totals:
- 72 groups in each file.
- 72 `Type` declarations.
- 636 `Value` entries.
- Type distribution: 1 `__NUM`, 1 `__CHAR`, 5 `__MALE`, 2 `__PER`, and 63 `__VAR`.
- No missing `Type` declarations and no empty `__VAR` value lists were reported.

Equal structure/counts do not establish that every translation is semantically correct or that all individual source values still match.

#### Limits of source-vs-Russian catalogue comparison

No complete English US runtime hash catalogue was found in the audited repositories. English US source strings live in code. The five-entry Canadian `.STR` file is not an English reference catalogue.

Consequently, the audit cannot truthfully calculate the complete set of missing Russian hashes, extra/unused Russian hashes, or all stale translations by comparing against an English hash table. The 12,852 source-less rows also cannot be classified as used/unused based on the TSV data alone.

### 11.4. Token expansion, placeholders, and formatting contract

The runtime translation mechanism is not a general printf-placeholder substitution system. `SetText()` and `AppendText()` accept game-specific tokens; `ExpandTokens()` reads token types and values from `text.ini`.

Reported token types include:
- `__NUM` — numeric argument, represented during translation by placeholders such as `@__NUM0`.
- `__STR` — string argument.
- `__CHAR` — character argument.
- `__VAR` — a value selected from a list in `text.ini`.
- `__GEN` and `__PER` — gender-aware name/value forms.
- `__MALE`, `__FEMALE`, `__NEUTER` — explicit gender variants.
- `__MP`, `__FP`, `__NP` — gendered plural forms.
- `__SING`, `__PLUR` — singular/plural variants.

Arguments are passed positionally by the caller, but translations may reorder placeholders while retaining their indexes. A translation can therefore change word order without changing the order in which the source code passes arguments.

A special `__NUM` behavior is reported: the value 1 can be inserted literally as `1`, while other numeric arguments remain placeholders. This enables translations to distinguish singular forms from other quantities. Preserve this behavior during any translator refactor.

The reported formatting sequence is:

```text
SetText / AppendText
        |
        v
ExpandTokens
        |
        v
Translate
        |
        v
ResolvePlaceholders
        |
        v
OnTextFormatted
```

This order is a compatibility contract:
- `ExpandTokens` creates the expanded lookup input and captures arguments.
- `Translate` hashes/looks up that expanded input.
- `ResolvePlaceholders` inserts the captured values into the translated template.
- `OnTextFormatted` applies additional postprocessing, including reported Canadian-English and special-day behavior.

A UTF-8 migration must not silently change which byte/string sequence is hashed, move translation before token expansion, or resolve placeholders before lookup.

The translator's runtime placeholders are distinct from printf formats such as `%s`, `%d`, or `%f`. The audit found no separate printf-style placeholder substitution mechanism in the runtime translation path. Other formatting systems in the game remain separate.

### 11.5. Multiline records and resource-specific markup

`ParseTsv()` in `StringTable.cpp` supports quoted fields, doubled quotes, and physical newlines inside quoted fields. A TSV parser that assumes one physical line per record would corrupt valid catalogue entries.

Localization resources also use different grammars; they are not one generic markup format:
- Game strings use `@TOKEN` and translator placeholders such as `@__NUM0`.
- Pirateopedia uses article/section markers such as `%Title%`, `%%Section`, image descriptions beginning with `#`, and links such as `<L:target>label</L>`; `PediaText.cpp` has its own parser and formatting behavior.
- Credits use separate directives of the form `|100|...`; the build tool validates the pipe-delimited structure and numeric parameter.
- Intro subtitles are timed records; the translated text is the fifth field. The overlay generator checks that the original phrase still matches before replacing it.
- `text.ini` values may contain escapes that are processed by `Unescape()`.

The shared UTF-8 layer should not require prematurely merging these distinct resource formats or parsers.

### 11.6. Hash keys and contextual limitations

The report states that the runtime lookup key is computed from the expanded string, using a rolling hash equivalent to:

```cpp
hash = hash * 33 + *c;
```

Therefore the key is derived from the exact expanded text, not from a stable symbolic identifier such as `MENU_NEW_GAME`.

Consequences:
- Text, whitespace, punctuation, and newlines affect the key.
- Changes to token values or expansion order can change dynamic keys.
- Identical expanded strings in different call sites share one hash and cannot receive different context-specific translations through the current catalogue schema.
- Small edits to source wording can orphan an existing translation even when the meaning did not change.
- The TSV schema has no explicit screen/callsite/context namespace.

A full count of repeated call-site phrases cannot be established from the catalogue alone; it requires call-site/runtime instrumentation or systematic extraction of formatter inputs.

### 11.7. Validation already present and remaining blind spots

The audit identified existing validation scripts/tests covering:
- TSV syntax and duplicate hashes.
- Translation presence and source-encoding labels.
- Source hash correctness where a source phrase exists.
- Placeholder multiset compatibility.
- Valid token/group references in translations.
- Gender and plural suffix constraints.
- Selected numeric agreement rules and known Russian regression cases.
- Pirateopedia structure and internal links.
- Credits formatting directives.
- Name-list structure and gender markers.
- Required localization resource presence.

Reported placeholder comparison:
- `strings.tsv`: zero placeholder mismatches among the 5,545 entries with source text.
- `strings-dynamic.tsv`: zero placeholder mismatches among all 6,843 entries.

The agent also reports checking simple printf-like patterns for source-bearing rows, with no mismatches found; this is not evidence that printf placeholders are part of the runtime translation engine.

Blind spots:
1. 12,852 static rows have no source phrase, so source/hash and placeholder compatibility cannot be checked for them.
2. There is no complete English US runtime hash catalogue for set-difference analysis.
3. Static automation cannot prove semantic quality or that every translated source remains current.
4. The audit did not run the entire test suite or perform an end-to-end playthrough.
5. Some text appears only in external resources or rare gameplay situations; a full playthrough is needed to reveal all missing localization coverage.

### 11.8. UTF-8 migration constraints from this audit

1. **Do not change the hash-key algorithm as part of the encoding migration.** Keep the same expanded text as lookup input until a separate, explicit key migration is designed.
2. **Preserve the order** `ExpandTokens → Translate → ResolvePlaceholders → OnTextFormatted`.
3. **Preserve the distinction** between static and dynamic catalogues. Dynamic hashes depend on already-expanded localized token values.
4. **Do not treat the source-less static corpus as validated.** Keep its uncertainty visible; restoring source phrases or establishing actual runtime usage is a separate data-quality task.
5. **Do not merge resource grammars prematurely.** TSV, `.STR`, INI, timed subtitles, Pirateopedia and Credits have separate structures and consumers.
6. **Preserve fallback to the original expanded string** when a translation key is absent, unless a separately reviewed localization policy changes this.
7. Keep existing catalogue files as UTF-8 source data where they already are; the UTF-8 runtime migration need not change their schema by default.
8. Treat language inventory/packaging separately from the enum: declared language IDs do not prove that translation assets exist.

### 11.9. Follow-up items

- Current-main selection, overlay mounting, table-open and missing-key paths were revalidated in §17.2. The actual `AssetIndex` conflict-resolution order under every loose/archive combination and a complete sweep of all `SetText`/`AppendText` call sites remain outside the completed check.
- The current count of 12,852 source-less static rows and their exporter provenance are confirmed in §17.5–§17.6; recovering their original phrases or proving runtime usage remains open.
- Consider a report-only/runtime extraction tool for collecting the actual expanded strings and their call sites; do not alter the existing key algorithm during UTF-8 work.
- Preserve dynamic-catalogue generation inputs from localized `text.ini` values.
- Keep the separate resource overlay and its fallback behavior intact.
- Add a dedicated source/usage inventory before attempting to remove apparently unused translations.
- Confirm language-resource packaging separately from declared language IDs.

### 11.10. Source files and audit references

The agent's report identifies these relevant sources at the audited main baseline:
- `src/core/TextFormat.h` / `src/core/TextFormat.cpp` — language IDs, token types, formatter lifecycle, translation and placeholder resolution.
- `src/core/StringTable.h` / `src/core/StringTable.cpp` — TSV parsing, static/dynamic tables, legacy `.STR` loading, lookup.
- `src/platform/WinMain.cpp` — startup language selection and token loading.
- `linux/winshim/kernel.cpp` — Linux system-language mapping.
- `src/core/AssetIndex.cpp` — loose-file overlay mounting and asset lookup priority.
- `localization/README.md`, `localization/ru/README.md` — documented locales and RU resource notes.
- `tools/localization/test_full_localization_audit.py`, `tools/localization/test_ru_catalogue_regressions.py` — catalogue/translation regression validation.
- `PediaText.cpp` and localization build tools — resource-specific Pirateopedia/Credits grammar.

Useful baseline links:
- [Main audit baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6)
- [Resources audit baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux-resources/commit/9670b872380232611887a65837e1841314b07fe7)
- [TextFormat.h](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/TextFormat.h)
- [TextFormat.cpp](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/TextFormat.cpp)
- [StringTable.cpp](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/StringTable.cpp)
- [AssetIndex.cpp](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/AssetIndex.cpp)
- [Localization README](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/localization/README.md)



## 12. String and WideString API semantics audit

**Agent report received:** 2026-12-23  
**Main repository baseline:** 448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6  
**Scope:** src/core/String.h, src/core/String.cpp, CRT/winshim conversion paths, and source-level consumer inventory.  
**Audit mode:** read-only. The auditor reports that no production code, tests, resources, documentation, branches, commits, or PRs were changed.  
**Evidence qualification:** findings marked verified were derived from the source at the exact baseline. The auditor attempted to build an empirical harness, but its run did not complete. No runtime measurements are claimed. Existing tests were inspected, not reported as executed in this audit.  
**Relationship to PR #79:** deliberately excluded. This audit describes the pre-PR-#79 state in which StringTable had not yet adopted the shared UTF-8 decoder.  
**Prior document note:** the agent found docs/string-usage-audit.md tied to a different commit (d8ce9db8…) and treated it as an unverified secondary source; the findings below are attributed to independent source inspection at this baseline.

### 12.1. Storage and API contract

Verified by the agent in String.h / String.cpp:
- String is BasicString<char>; WideString is BasicString<wchar_t>. Both use the same template implementation and a preceding allocation header containing capacity and length.
- Length and capacity are measured in stored elements. For narrow String, this means bytes; for WideString, it means wchar_t code units.
- The underlying m_chars buffer is public. The agent counted roughly 905 source-tree references, making direct buffer access the main route through which byte-oriented assumptions leak into consumers.
- There are no move operations, no implicit conversion to const char* or standard string types, and no direct String/WideString conversion operator. Bridges to std::string are written manually at call sites.
- InitFormat assigns the shared empty buffer without freeing an earlier allocation and is documented for uninitialized storage. Assign and AssignSub handle exact self-aliasing as a no-op, but do not provide general overlapping-source semantics.
- The report notes that the shared empty block is used by both narrow and wide specializations. This implementation detail should be retained in mind during any allocator or storage refactor.

### 12.2. Narrow String semantics

The narrow API is byte-oriented, not Unicode-aware:
- Constructors, append, copy, length, capacity, buffer access, slicing, insertion/deletion, replacement, tokenization, trimming, searching, comparison, and word wrapping all operate on bytes or NUL-terminated byte strings.
- Mid, Left, Right, Delete, and Insert can split a UTF-8 sequence when used with byte offsets.
- Find, FindOneOf, and ReverseFind return byte positions. ReverseFind temporarily writes a NUL in the buffer from a const method; its before boundary is exclusive.
- AppendChar('\0') is a no-op. ReleaseBuffer(-1) derives length using strlen, so embedded NUL terminates the logical string.
- Trim, FindWord, and punctuation/word-boundary decisions use CRT byte classification. The Linux build deliberately holds the C locale for narrow comparisons/classification, so Cyrillic bytes are not treated as letters by these CRT routines.
- WordWrap(width) interprets width in bytes, operates on ASCII spaces, and has byte-oriented punctuation logic. It is not a display-width or code-point-width API.
- Unescape converts hexadecimal/octal escapes to one byte. Encrypt/Decrypt add/subtract one from each byte and are transforms, not encoding conversions.
- Equality is strcmp: deterministic byte comparison, with no case folding or Unicode normalization. The class itself has no Unicode case-conversion or collation API.
- FormatV estimates an output buffer and then calls vsprintf; the report found no effective bound in the Linux winshim path.

The agent also reports that Replace(const char*, const char*) has a scan advancement based on strlen(start)+1 that may move beyond the logical string. The audit did not confirm an out-of-bounds read by runtime execution; treat this as a source-level concern requiring a focused follow-up, not as a reproduced defect.

### 12.3. WideString and conversion semantics

Verified at this baseline:
- Linux builds use -fshort-wchar; Windows x64 MSVC also uses 16-bit wchar_t. The report therefore identifies WideString as a sequence of UTF-16 code units on both platforms.
- The Linux compatibility layer substitutes project-specific wide CRT functions; using the native glibc wide-character ABI with this short-wchar build would be incompatible.
- Wide length, slicing, append, and comparisons are code-unit operations. Surrogate pairs are not combined into Unicode scalar values by the reported wide CRT paths. Wide case folding is limited to ASCII A–Z.
- Linux narrow/wide conversion explicitly interprets narrow bytes as CP1251 and maps unsupported wide units to '?'. A UTF-8 byte sequence passed to WideString::AssignNarrow is therefore interpreted as multiple CP1251 characters rather than decoded as UTF-8.
- Wide-to-narrow conversion processes 16-bit units independently; a supplementary-plane character represented by a surrogate pair is reported to become two '?' bytes in the audited path.
- On Windows, the corresponding %S conversion goes through the MS CRT and depends on the active C locale / ANSI code page. The agent therefore identified a platform-dependent conversion contract, unlike the explicit CP1251 behavior in the Linux shim.
- The conversion path is not a lossless UTF-8 bridge. The policy for unsupported characters and surrogate pairs remains unspecified.

### 12.4. High-impact consumer groups

The agent's source inventory identified these areas as the most exposed to byte/code-unit assumptions:
- **Pedia alphabet navigation:** the alphabet is treated as one byte per letter; indexing and one-element slicing will fail for multibyte UTF-8 letters.
- **Text truncation and wrapping:** code paths remove the final byte, use byte-based width limits, and copy through fixed buffers. A cut can leave an invalid UTF-8 prefix.
- **Name editing:** existing delete-last-character paths in NewGame operate on a byte offset.
- **Subtitles and formatted text:** width and capacity calculations use byte counts, while destination arrays are bounded or copied with C string functions.
- **Map city lists:** sorting and fixed-size name buffers are byte-based.
- **Pedia style ranges and token processing:** stored offsets and token boundaries are byte offsets. ASCII token syntax is much safer than arbitrary localized text.
- **Resource paths and persistent identifiers:** AssetIndex name hashing/CRC and encrypted FPK names are byte-sensitive. INI .pse data also uses the byte-wise transform.
- **CRT and platform boundaries:** narrow case folding, ctype, %S, ANSI Win32 paths, and the Linux winshim define important encoding boundaries.

The report gives approximate regex occurrence counts across src/** (including comments): m_chars 905, Length() 242, Format/InitFormat/FormatV 97, WideString 66, GetBuffer/ReleaseBuffer 33, plus multiple additional search/trim/printf/conversion families. These are inventory indicators, not verified counts of distinct live call sites.

### 12.5. UTF-8 migration classification

The agent proposed the following source-level classification:

| Class | Examples | Migration interpretation |
|---|---|---|
| Safe for valid UTF-8 when restricted to ASCII syntax | Byte equality, ASCII delimiters in tokenization/splitting, ASCII token-name comparison, raw byte append/copy, and the pre-translation hash over ASCII source strings | UTF-8 is self-synchronizing and ASCII bytes do not occur inside multibyte sequences. This does not make these operations Unicode-aware. |
| Needs review | Word-boundary and punctuation logic, trimming, case-insensitive map-name sorting, final-text hash behavior, and parsing helpers | Results can differ for non-ASCII text or by platform/locale even when byte sequences are valid. |
| Must change for UTF-8 user-visible text | Pedia alphabet iteration, text truncation by final byte, name deletion by byte, width/length assumptions, formatting buffer estimates, and fixed-buffer copies | These rely directly on one byte per character or on byte lengths as user-visible character limits. |
| Legacy byte boundary | FPK names and hashes, .pse encryption, CP1251 conversion tables, the one-byte ellipsis, and existing font keys | These bytes are part of existing resource/file identity or rendering contracts. Do not silently convert them with the runtime text representation. |

One reported safe island is especially relevant to localization: the translation hash is calculated from expanded English source text with numbered placeholders. As long as that input remains ASCII and the expansion order is unchanged, changing the storage encoding of translated output does not by itself change that lookup key. By contrast, the post-format pirate-day hash and AssetIndex name CRC are over final/name bytes and can change when byte representation changes.

### 12.6. Formatting and buffer-safety blocker

The most significant migration blocker reported by this audit is the interaction between String::FormatV and the current %S conversion:
- The format-length estimator counts wide input using wcslen, i.e. 16-bit code units.
- At the audited baseline, the Linux %S path emits one CP1251 byte per wide unit, so that estimate matches the current output model.
- If %S is changed to emit UTF-8, the estimate can undercount output by up to several bytes per unit. The report's example is six Cyrillic wide units: six estimated bytes versus twelve UTF-8 bytes.
- The formatter then passes the estimate to GetBuffer and calls vsprintf. The audited Linux winshim passes INT_MAX to its formatter, so it does not restore a meaningful destination bound.

**Do not change the %S encoding contract in isolation.** First define whether %S remains a legacy CP1251 boundary or becomes an explicit UTF-8 conversion, then make the estimator count the actual encoded output length and use a genuinely bounded formatting implementation. This finding is a source-derived risk; the auditor did not complete a runtime reproduction.

### 12.7. Existing tests and reported gaps

The agent inspected existing coverage in:
- tests/test_string_class.py
- tests/test_string_wide_16.py
- tests/test_cp1251_compat.py
- tests/test_utf8_primitives.py
- tests/test_text_wrap_contracts.py
- tests/test_string_catalogue_runtime.py
- linux/tests/crtcheck.cpp

The report says existing narrow-string tests intentionally treat UTF-8 as opaque bytes, and the wide tests stabilize some ASCII conversion behavior. The following gaps were identified for future regression work (recommendations, not implementation decisions):
1. UTF-8 fixtures for narrow WordWrap, Trim, FindWord, and CollapseRuns.
2. Non-ASCII case/search coverage for Ё/ё and European diacritics, on narrow and wide paths.
3. Explicit supplementary-plane/surrogate-pair behavior and malformed UTF-8 policy.
4. Real CP1251 table conversion tests for narrow/wide round trips rather than ASCII-only stubs.
5. Tests proving formatter capacity is sufficient for the actual encoded %S output.
6. Long localized text through g_strBuffer, formatter output, map-name arrays, and code-point-safe truncation.
7. Locale-difference tests for C locale and relevant legacy Windows code pages.
8. Mixed narrow/wide empty-string allocation tests.

No test execution result is attributed to this audit.

### 12.8. Migration recommendations and unresolved decisions

The agent recommended this order; it is recorded as a proposal, not an approved implementation plan:
1. Define separate contracts for UTF-8 text, legacy CP1251 byte blobs, and byte-oriented identifiers.
2. Resolve and harden formatting boundaries before changing %S; replace unbounded formatting and make size estimation reflect encoded byte output.
3. Add explicit narrow/wide conversion adapters and an explicit policy for unmappable characters.
4. Make text buffers and truncation code safe for multibyte sequences.
5. Migrate text-facing indexing/slicing and Pedia alphabet operations to code-point-aware APIs, keeping byte operations available for identifiers.
6. Only then change the runtime text source/storage encoding.
7. Preserve byte-sensitive FPK, .pse, CRC/hash, and legacy font-key contracts unless a separately versioned format is designed.

Open design questions retained from the report:
- Should %S remain a CP1251 compatibility boundary, or become UTF-8?
- What should wide-to-narrow conversion do with unmappable characters: reject, replace, or deliberately allow lossy output?
- Are surrogate pairs supported in WideString, or is a documented BMP-only contract intended?
- Is the absence of Cyrillic case folding under the Linux C locale an intentional limitation or a defect to fix independently?
- Should WordWrap(width) remain byte-based for legacy callers, or should text layout receive a separate display-width API?
- What encoding/shape will the Pedia alphabet resource use after migration?
- Should the InitFormat uninitialized-storage precondition be formalized with tests or assertions?
- The reported Replace(const char*, const char*) scan advancement needs an isolated bounds review.

### 12.9. Required revalidation

Before treating these findings as current-main facts or implementing migration work, re-check:
- String.h / String.cpp and all formatting estimator/CRT call paths after PR #79 and later changes.
- Linux winshim and Windows CRT conversion semantics, especially %S, locale use, and buffer bounds.
- High-impact Pedia, NewGame, TextWrap, subtitle, map-list, and TextFormatter consumers.
- Whether the source inventory counts still correspond to live consumers on current main.

Useful baseline links:
- [String API audit baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6)
- [String.h at audited baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/String.h)
- [String.cpp at audited baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/String.cpp)
- [Linux CRT compatibility implementation](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/linux/winshim/crt.cpp)



## 13. Text-file encoding and import-boundary audit

**Agent report baselines:**
- Main repository: `448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6`.
- Resources repository: `9670b872380232611887a65837e1841314b07fe7`.

The audit was read-only. No source, resource, test, or documentation files were changed by the auditor. The report inspected the implementation and the exact pinned resource trees; it did not claim that every encoding recognized by the detector occurs in shipped resources.

### 13.1. Actual encoding inventory

The project does not have one universal text-file encoding. The pinned repositories contain at least these distinct formats:

| Source | Observed format | Import path |
|---|---|---|
| Inspected English text/INI resources under `Assets/lang0/` | UTF-16 LE with BOM (`FF FE`) | `TextFileStream` selects wide mode; consumers retain their existing wide-read and conversion paths (including `ReadNameLine` for name tables) |
| Russian runtime overlay under `localization/ru/` | CP1251 without BOM | `TextFileStream` → narrow `String` as raw bytes |
| `strings.tsv`, `strings-dynamic.tsv`, `catalogue.tsv` | UTF-8 | Localization tools and/or `StringTable`; runtime catalogue strings are converted to CP1251 |
| Original `Assets/Pak/text.ini` and the inspected INI/CSV/terrain files | ASCII-only, without BOM | Existing narrow text readers |
| `dist/KeyMap_WASD.ini` | UTF-16 LE with BOM | `IniFile` → `TextFileStream` |
| `dist/KeyMap_Vim.ini` | UTF-8 with BOM | Narrow `IniFile` path; BOM skipped, UTF-8 bytes retained |

ASCII-only files cannot identify a unique ASCII-compatible encoding from their contents: the same bytes are valid ASCII, UTF-8, CP1251, and many other encodings. Their format should be recorded as ASCII content, not overclaimed as a uniquely identified encoding.

The report identified nine Russian runtime files in the main repository as CP1251 without BOM, including `CityNames_ENU.txt`, `opedia_ENU.txt`, `Credits_ENU.txt`, `text.ini`, `Location_Names_ENU.txt`, `PirateNames_ENU.txt`, `ShipNames_ENU.txt`, and the two opening subtitle files under `localization/ru/lang0/`. The existing `tools/localization/test_runtime_text_encoding.py` checks their raw bytes and CP1251 decoding; the report says this test passed on the pinned baseline.

The later UTF-8-BOM conclusion for English `Assets/lang0/` resources was incorrect. A recheck of the exact pinned resources commit `9670b872380232611887a65837e1841314b07fe7` confirms that the English name-table files begin with `FF FE` and are UTF-16 LE with BOM, not UTF-8. The four Package C source files are:

| Resource | Size | First bytes / format |
|---|---:|---|
| `citynames_enu.txt` | 1,404 B | `FF FE` — UTF-16 LE with BOM |
| `location_names_enu.txt` | 4,534 B | `FF FE` — UTF-16 LE with BOM |
| `piratenames_enu.txt` | 2,100 B | `FF FE` — UTF-16 LE with BOM |
| `shipnames_enu.txt` | 19,406 B | `FF FE` — UTF-16 LE with BOM |

The other inspected `.txt` and `.ini` resources in the same `Assets/lang0/` directory, including credits, opening subtitles and Pirateopedia, were also verified as UTF-16 LE with BOM. `TextFileStream` therefore selects wide mode rather than preserving UTF-8 bytes in narrow mode. For the name tables, `ReadNameLine` continues through the existing `ReadLineWide` and CRT narrowing path. This is the current compatibility route; Package C must not send English US/Canada files to `ReadUtf8TextAsset`. This finding is tied to the pinned resource snapshot, not a guarantee about every installed FPK.

Additional resource findings:
- `Assets/Pak/text.ini`, `landscape.ini`, the inspected settings INIs, `Config.ini`, four audio CSV files, and all 58 referenced terrain `*_S.dat` files contain ASCII text without BOM.
- The inspected `Assets/lang0/` text and INI resources (including `keymap_enu.ini` and `laptop_enu.ini`) are UTF-16 LE with BOM. `dist/KeyMap_WASD.ini` is also UTF-16 LE with BOM; `dist/KeyMap_Vim.ini` is UTF-8 with BOM.
- Four controller-anchor JSON files are ASCII and use their own `fopen("rb")`/JSON parsing path.
- `Assets/Pak/waterheights.txt` contains high bytes and was not identified as ordinary language text; no direct first-party reader was found in the inspected source. Do not convert it without establishing its format.

The inventory is a snapshot of the pinned resource repository, not proof that every user's installed original FPK has exactly the same contents.

### 13.2. `TextFileStream` is a two-mode reader, not a Unicode decoder

Source inspected: `src/core/TextFile.h`, `src/core/TextFile.cpp`, `src/core/FileStream.h/.cpp`, and the relevant asset-stream implementation.

`FileStream` reads and writes raw bytes. `TextFileStream` adds a BOM check and chooses between:
- a narrow byte buffer copied into `String`; or
- a wide buffer interpreted as 16-bit `wchar_t` units and exposed through `WideString`.

On Linux, `-fshort-wchar` makes the wide representation 16-bit. It is UTF-16-code-unit storage, not a sequence of Unicode scalar values. Surrogate pairs are not combined by this reader or by the audited `WideString` path.

The report's source-derived BOM behavior on the audited Linux configuration is:

| Input | Detector behavior | Actual consequence |
|---|---|---|
| UTF-8 with BOM (`EF BB BF`) | Narrow mode; skips 3 bytes under `PIRATES_BUGFIX` | Preserves remaining UTF-8 bytes; does not validate or decode them |
| UTF-8 without BOM | Narrow mode; skips nothing | Copies bytes without UTF-8 validation |
| UTF-16 LE (`FF FE`) | Wide mode; skips 2 bytes | Works for the little-endian 16-bit Linux representation |
| UTF-16 BE (`FE FF`) | Wide mode; skips 2 bytes | Does not byte-swap; code units are wrong on little-endian Linux |
| UTF-32 LE (`FF FE 00 00`) | Matches the UTF-16 LE prefix first; skips only 2 bytes | The remaining two BOM bytes enter the payload and the file is read as 16-bit units |
| UTF-32 BE (`00 00 FE FF`) | Wide mode; skips 4 bytes | Payload is still divided/read as 16-bit units, not UTF-32 |
| CP1251 or another 8-bit encoding without BOM | Narrow mode | All such inputs are indistinguishable to the reader |

The key distinction is between **recognition** and **decoding**: a BOM match does not mean that the corresponding encoding is correctly decoded. In particular, the current `m_bWide` flag does not encode endianness or distinguish UTF-16 from UTF-32.

Other source-derived edge cases reported:
- UTF-8 validity is not checked with or without a BOM.
- Wide loading uses a byte-count-to-16-bit-unit calculation; an odd trailing byte is discarded from the logical wide length.
- The result of the raw read in `LoadText` is not fully checked against the requested byte count.
- Unpaired UTF-16 surrogate units are not validated.
- A two-byte `FF FE` prefix is enough to select UTF-16 LE, including the prefix of a UTF-32 LE BOM.
- In the non-`PIRATES_BUGFIX` path, UTF-8 BOM handling differs and may interpret UTF-8 bytes as wide units; the report's current Linux build uses the fixed branch.

These are implementation findings, not claims that UTF-16 BE or UTF-32 files occur in the pinned resources. The reported real wide resources are UTF-16 LE.

### 13.3. Readers and conversion boundaries

The audit identified these main `TextFileStream` consumer groups:
- `IniFile`: configuration, language token files, keymaps, landscape/wake/water settings, and INI-like animation `.Time` files.
- `NameTables`: city, ship, location, and pirate names.
- `Pedia`: encyclopedia index, titles, and articles.
- Credits and opening subtitles: `ReadTextAssetLines` / `ReadTextLines`.
- `CsvTable`: the four inspected ASCII audio CSV files.
- Terrain surf lines: ASCII numeric `*_S.dat` files referenced from landscape configuration.

For wide files, common consumers convert through `String::AssignWide` or `%S` to the current narrow representation. On Linux, the audited winshim uses explicit CP1251 conversion (`Windows1251ToWide` / `WideToWindows1251`); it is not selected by the user's UTF-8 locale. Native Windows CRT behavior may depend on the machine's ANSI code page.

Not all text-like data uses `TextFileStream`:
- `StringTable` reads TSV as raw bytes and performs its own UTF-8 decoding/conversion to CP1251. This is a separate, explicit import path.
- Controller-anchor JSON uses `fopen("rb")` and a custom parser.
- Test/headless scripts use stdio.
- Font, `.STR`, FPK, and save-game data are binary formats and must not be swept into a generic text conversion.

A subtle resource naming detail was also recorded: the active `PiratesTextFormatter` adds the underscore to the language suffix, so generated names such as `_enu` match the actual resource filenames.

### 13.4. Additional stream semantics and compatibility risks

- `ReadLine` and `ReadLineWide` split on LF. LF and CRLF work; CR-only is not a line separator. The writer emits CRLF.
- `ReadLineNarrow` in wide mode reports the number of UTF-16 code units read, which is not necessarily the number of bytes in the resulting narrow `String`.
- `TextFileStream::Seek` and `GetLength` use byte units for narrow text and 16-bit code-unit units for wide text; `FileStream::Seek` itself uses byte offsets.
- `WriteLine` selects narrow or wide writing from the mode flag. It does not automatically add a BOM. A wide file written without a BOM may therefore not be recognized as wide when reopened.
- Raw buffers can contain NUL, but subsequent C-string operations and wide-string functions stop at the first NUL. Embedded NUL is not a safe text payload contract.
- The FFont path remains byte-oriented: glyph lookup uses a byte key and rendering iterates the narrow string by `char`. UTF-8 sequences would be looked up as multiple glyphs, not one code point.

### 13.5. Recommended import architecture

The auditor recommends **keeping the legacy `TextFileStream` behavior stable and introducing a separate UTF-8 reader/import boundary**, rather than extending the current `m_bWide` flag with another loosely defined mode.

The proposed reader should read raw bytes, receive the expected source encoding explicitly, validate any BOM against that declaration, decode strictly, and return a UTF-8-specific type rather than silently returning the legacy `String`. Import adapters should be explicit for known sources:
- CP1251 without BOM → UTF-8.
- UTF-16 LE with BOM → UTF-8.
- UTF-8 with BOM → validate and remove BOM.
- UTF-8 without BOM → strict validation.
- ASCII → UTF-8 unchanged.
- UTF-16 BE → support only when byte swapping and tests are implemented for a real requirement.
- UTF-32 → reject until a concrete source requires it.

Do not use heuristic encoding detection. ASCII bytes cannot distinguish encodings, CP1251/CP1252 overlap, and arbitrary byte data can coincidentally pass UTF-8 validation. For each file or file family, declare the expected encoding; use BOM as a consistency check, not as the only source of truth.

The recommended migration order is:
1. Preserve the observed file/BOM inventory and add fixtures from the exact pinned resources.
2. Add the separate strict UTF-8 reader and explicit import adapters without changing legacy readers.
3. Migrate selected consumers incrementally, allowing a temporary explicit UTF-8 → CP1251 adapter while the old renderer remains.
4. Migrate the text core, formatter, layout, and font renderer as a coordinated set before making UTF-8 the runtime representation.
5. Migrate remaining text-file writing/configuration paths and only then consider retiring CP1251 compatibility.
6. Keep binary formats, FPK identifiers, fonts, `.STR`, and save files outside automatic text conversion.

This is a proposal from the audit, not an approved implementation plan.

### 13.6. Test coverage and CI evidence

The report inspected existing coverage in:
- `tests/test_text_encoding.py`
- `tests/test_string_wide_16.py`
- `tests/test_cp1251_compat.py`
- `tools/localization/test_runtime_text_encoding.py`
- `tests/test_wasd_keymap.py`
- `tests/test_vim_keymap.py`

Reported gaps include actual UTF-16 BE decoding, UTF-32 rejection/handling, strict valid and malformed UTF-8, pinned English UTF-16 LE `Assets/lang0` resources and Russian CP1251 resources through `TextFileStream`, odd-length UTF-16 and partial reads, unpaired surrogates, embedded NUL, CR-only/mixed line endings, byte/unit seek contracts, write/reopen BOM behavior, and integration tests for NameTables/Pedia/Credits/subtitles.

The auditor reports that the **existing** workflow run for baseline `448b6a9` succeeded, including Python tests, localization tests, Russian catalogue validation, Linux build, and CTest: [workflow run 51236962614](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/51236962614). This was not a new CI run performed as part of the audit.

### 13.7. Open questions and required revalidation

Open questions:
- What exact external consumer or source specification defines `waterheights.txt`?
- Which XML, shader, `gamepad.ini`, `laptop_enu.ini`, and third-party/Gamebryo resources are consumed outside the searched first-party call sites?
- Do users' installed FPK packages match the pinned resource snapshot?
- What behavior should native Windows use when its ANSI code page differs from CP1251?
- Is there any concrete requirement for UTF-16 BE or UTF-32 support?
- What are the full inventory and encodings of dynamically generated `.Time` files?

Before treating these findings as current-main facts, revalidate `TextFileStream`, its active consumers, the CRT conversions, and resource paths against current main. Preserve the exact pinned resource hashes when creating regression fixtures.

Useful baseline links:
- [Text-file audit main baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6)
- [Text-file audit resources baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux-resources/commit/9670b872380232611887a65837e1841314b07fe7)
- [TextFile.cpp at audited baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/TextFile.cpp)
- [TextFile.h at audited baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/TextFile.h)
- [FileStream.cpp at audited baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6/src/core/FileStream.cpp)


## 14. Cross-audit UTF-8 migration plan

**Status:** historical architecture and rollout proposal. It was written before the implementation PRs listed in §20. The current implementation status, remaining gaps, and active work packages are maintained in §20; use that section for present-day planning.

**Historical planning baseline:** main was c0a4d94c4c967ed23c275f7974c677265fa2eb77 (confirmed identical to the PR #81 base when this section was prepared). Audit source baselines differ by domain:
- Font/rendering and text input: older main baseline f5c5e451829d5e03be512a3a3f4a9cc7132b8471; resources 9670b872380232611887a65837e1841314b07fe7.
- Original save-game/binary serialization and localization findings: main baseline 448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6; these still need current-main closure. String/WideString and TextFileStream were subsequently revalidated against c0a4d94 and are recorded in §16. Text-file and localization/resource inventories use resources 9670b872380232611887a65837e1841314b07fe7.
- PR #79 (2652aafb86fd52621cdc445b8f03fa15b1489471) is present in planning main, but was not included in the 448b6a9 source audits. It changes the StringTable decoder path, not the general String, TextFileStream, font, input, or save contracts.

### 14.1. Executive synthesis

The six audits converge on one core conclusion:

**UTF-8 migration is a coordinated text-pipeline change, not a string typedef change or a file-conversion campaign.**

The project currently has several distinct byte contracts:
- User-visible runtime text is predominantly represented by legacy narrow bytes, with Russian runtime content commonly in CP1251.
- The inspected English text/INI resources under `Assets/lang0/` are UTF-16 LE with BOM and enter `TextFileStream`'s wide path; `Assets/Pak/text.ini` is a separate ASCII-only, no-BOM resource.
- Localization TSV catalogues are UTF-8 but are currently converted to CP1251 by StringTable.
- Some configuration, CSV, and terrain resources are ASCII-only.
- Resource names, hashes, encrypted INI data, save fields, font keys, and third-party stream strings are byte-sensitive formats or identifiers, not generic display text.

The present barriers are connected:
- String operations count and slice bytes.
- Formatting and fixed buffers assume legacy output sizes.
- Text input inserts bytes through a legacy path and does not provide complete UTF-8/IME handling.
- Wrapping, truncation, Pedia navigation, and glyph lookup assume one byte per visible character.
- FFont uses legacy byte glyph keys and unversioned font resources.
- TextFileStream selects narrow bytes or 16-bit wide units, but is not a strict UTF-8 decoder.
- Saves and binary assets have established byte layouts that cannot be silently re-encoded.

Therefore, the recommended target is a **separate, explicit UTF-8 text path**, introduced alongside legacy paths and migrated consumer group by consumer group. Existing CP1251 and binary compatibility must remain until every consumer of each legacy boundary has been migrated and verified.

### 14.2. Target architecture

The target pipeline is:

1. Read raw bytes through FileStream or AssetStream.
2. Select a decoder from the declared source format, not a heuristic.
3. Decode strictly from the formats actually present: UTF-8, UTF-16 LE, CP1251, and ASCII.
4. Return a UTF-8-specific text representation, distinct from legacy String and byte-oriented identifiers.
5. Use Unicode-aware operations for text iteration, slicing, editing, comparison, and display layout.
6. Render through code-point glyph lookup and font metrics.
7. Save through explicit persistence adapters; retain legacy byte fields and introduce versioned UTF-8 fields only where required.

This does **not** mean every String becomes UTF-8 in one change. During migration, existing String and TextFileStream contracts remain available to legacy call sites. New UTF-8-facing APIs must make the encoding visible in their type or function names so callers cannot accidentally pass UTF-8 bytes into CP1251 consumers.

The implementation does not need a large Unicode framework merely to establish this boundary. Use the existing strict UTF-8 primitives for decoding and scalar iteration where sufficient. Any additional dependency for full Unicode case mapping, normalization, grapheme segmentation, or shaping must be justified by the selected language scope.

### 14.3. Cross-audit dependency map

| Dependency | Needed by | Why it comes first |
|---|---|---|
| Source inventory, pinned fixtures, compatibility baselines | All later work | Prevents accidental changes to real resource bytes and old saves |
| Explicit text/identifier/legacy-byte contracts | File import, String API, localization, input, saves | Prevents one char pointer representation from silently changing meaning |
| Safe formatting and bounded buffers | Every UTF-8 producer and consumer | UTF-8 output may require more bytes than legacy CP1251 output |
| UTF-8 text operations and clear indexing units | Layout, Pedia, editing, search, formatting | Byte indexing cannot safely stand in for code-point or grapheme indexing |
| Font lookup and layout based on Unicode scalars | Every visible migrated text consumer | Valid UTF-8 bytes are not independently renderable glyphs |
| UTF-8 input and IME handling | Player/ship names and other editable text | Keyboard events and committed text are different inputs |
| Explicit file adapters and migrated consumers | Pedia, names, credits, subtitles, config/catalogue text | Source files have multiple known encodings and different consumers |
| Versioned persistence adapters | User names, save descriptions, save extensions | Existing save layout and filenames are compatibility contracts |

The critical path is:

**contracts → regression fixtures → formatting/buffer safety → UTF-8 text API → layout/font support → consumer migration.**

Input handling and file-reader integration can be developed as parallel tracks after the UTF-8 text contract is defined. Persistence changes must be designed separately and must not break reading existing saves.

### 14.4. Invariants throughout the migration

1. **No heuristic encoding detection.** Each file or file family has a declared encoding. BOM is checked for consistency, not treated as sufficient format metadata. ASCII-only bytes cannot identify a unique encoding.
2. **No global reinterpretation of String.** Legacy callers continue to receive the byte encoding they currently expect until explicitly migrated.
3. **No implicit UTF-8-to-CP1251 conversion.** CP1251 conversion remains an explicit compatibility adapter. Its Ё/ё and dash folding is unsuitable for lossless user names and saves.
4. **No silent conversion of identifiers.** FPK names, asset CRC/hash inputs, encrypted .pse content, paths, font keys, and engine object names retain their own documented byte contracts.
5. **No in-place rewrite of old binary layouts.** Existing saves, FPK archives, .STR, .fnt, NIF/Gamebryo streams, and other binary resources remain readable byte-for-byte. A new encoding requires a versioned field, chunk, or format.
6. **No formatter encoding change in isolation.** %S, AssignWide, and AssignNarrow must not silently change meaning while their size estimator and callers still assume one CP1251 byte per wide unit.
7. **No byte-based visible-character operations in migrated UI.** Truncation, cursor movement, deletion, Pedia alphabet iteration, and text width must use the unit owned by the relevant subsystem.
8. **No implicit normalization.** Preserve source code-point sequences unless a specific comparison/search policy explicitly requires normalization. Normalization must not alter persisted names or resource identity.
9. **Fallback behavior remains deliberate.** Localization lookup fallback, original expanded source strings, partial RU overlays, and legacy asset lookup must retain their documented behavior until replaced by an explicitly tested policy.

### 14.5. Recommended implementation phases and exit criteria

#### Phase 0 — Revalidate the audit against current main and freeze compatibility fixtures

Work:
- Font/rendering and text-input revalidation is complete in §15; String/WideString and TextFileStream revalidation is complete in §16, all against c0a4d94.
- Serialization and localization still require current-main closure. PR #79's limited StringTable decoder impact was checked during the §16 revalidation.
- Record the actual resources submodule pointer and preserve the pinned resources commit 9670b87.
- Add or identify golden byte fixtures for the pinned English UTF-16 LE `Assets/lang0` text/INI resources, Russian CP1251 overlays, UTF-8 TSVs, `dist` keymaps, existing saves, FPK/name data, and legacy font files.
- Resolve which reported call sites are still reachable; mark dead code as such instead of migrating it automatically.

Exit criteria:
- Every high-impact finding has one of three statuses: confirmed-current, changed/superseded, or unresolved.
- Baseline file/resource hashes and representative old save/resource fixtures are recorded.
- No implementation begins based solely on a stale source line or old call graph.

#### Phase 1 — Define representation and conversion contracts

Work:
- Define separate concepts for UTF-8 user-visible text, legacy CP1251 bytes, byte-oriented identifiers, filesystem paths, and UTF-16 ABI/interoperability data.
- Decide the API boundary for UTF-8 values: a distinct type or an equally explicit wrapper/API contract. Do not rely on comments attached to ordinary String.
- Define strict failure behavior for malformed UTF-8 and unsupported source encodings.
- Define explicit conversion functions for the formats actually present: UTF-8, UTF-16 LE, CP1251, and ASCII.
- Keep UTF-16 BE and UTF-32 unsupported unless a real resource or external requirement is established.

Exit criteria:
- Each existing text source family has an expected encoding and a named import adapter.
- Each conversion specifies whether it is lossless, rejecting, or deliberately lossy.
- Identifiers and persisted user text are not routed through lossy catalogue compatibility mapping.

#### Phase 2 — Remove formatter and buffer-safety blockers

Work:
- Replace unsafe/unbounded formatting paths, including String::FormatV estimate-plus-vsprintf and relevant winshim behavior, with genuinely bounded output.
- Ensure output sizing counts bytes in the actual destination encoding, not wide code units or assumed one-byte output.
- Audit fixed buffers and copies highlighted by the reports: g_strBuffer, TextFormatter output, map-name buffers, subtitle/Pedia paths, and TextWrap copies.
- Define safe truncation behavior for legacy byte strings and UTF-8 strings separately.

Exit criteria:
- Formatting rejects or reports insufficient output capacity without writing out of bounds.
- Regression tests cover long ASCII, CP1251, and multi-byte UTF-8 output.
- A future UTF-8 encoding policy cannot make formatter sizing silently undercount.

#### Phase 3 — Introduce the UTF-8 text API without migrating all consumers

Work:
- Build on existing strict Utf8::DecodeNext, validation, counting, and offset helpers.
- Provide the minimum operations needed by migrated code: validation, scalar iteration, byte-offset lookup, code-point-aware slicing/truncation, append, and explicit conversion boundaries.
- Keep raw byte operations available for identifiers and legacy payloads; do not redefine them to mean Unicode operations.
- Define comparison, case handling, normalization, and invalid-input behavior explicitly. Do not inherit CRT locale behavior accidentally.
- For editable text, determine whether the accepted input scope requires grapheme-cluster boundaries rather than code points alone.

Exit criteria:
- Unit tests prove valid scalar traversal, boundary handling, malformed-sequence rejection, and correct byte offsets.
- Tests demonstrate that legacy byte operations have not changed.
- No migrated API accepts arbitrary String where UTF-8 is required without an explicit conversion.

#### Phase 4 — Migrate text measurement, layout, and font rendering

Work:
- Replace byte-count layout assumptions with metrics supplied by the text/font layout path.
- Update wrapping, visible-character counting, ellipsis/truncation, markup ranges, Pedia letter iteration, and deletion of the last visible character.
- Introduce code-point-based glyph lookup and a versioned font format/loader while retaining support for all existing .fnt resources.
- Build new atlases for the agreed initial language set, including Russian Ё/ё, required Latin characters/diacritics, and typographic punctuation.
- Keep complex shaping, bidirectional scripts, and combining-mark positioning as separately scoped work unless the target language set requires them in the first release.

Exit criteria:
- Existing legacy fonts still load and render unchanged.
- New fonts render every character in the agreed initial language coverage.
- Wrapping, clipping, ellipsis, Pedia navigation, and markup use consistent offsets/metrics.
- UTF-8 text is never rendered by iterating each encoded byte as a glyph.

#### Phase 5 — Migrate text input and editing

Work:
- Make committed text input a separate event/data path from physical key commands.
- Implement complete UTF-8 decoding for SDL text input and handle composition events/IME.
- Trace and implement the equivalent native Windows text path without assuming a universal ANSI code page.
- Migrate the active NewGame.cpp player/ship name flow first; do not spend effort on widgets that remain unreachable.
- Use the selected code-point/grapheme policy for cursor movement, Backspace/Delete, length limits, and validation.

Exit criteria:
- Russian and supported Latin text can be entered, displayed, edited, and saved without byte splitting.
- IME composition is handled correctly on supported SDL platforms.
- Physical key bindings continue to work independently of committed text input.
- Name length limits are explicit (bytes versus user-visible text units) and tested.

#### Phase 6 — Add explicit UTF-8 file import and migrate selected text consumers

Work:
- Add a UTF-8 reader/import API separate from legacy TextFileStream; it reads raw bytes, uses an explicit declared source encoding, validates strictly, and returns the UTF-8 text representation.
- Retain the current legacy reader for existing callers until each consumer has migrated.
- Start with a small, low-risk consumer group, then migrate Pedia, names, credits, and subtitles in independently testable steps.
- Keep ASCII INI/CSV/terrain parsing byte-oriented where that is the actual format contract; do not convert binary or unexplained high-byte data such as waterheights.txt.
- Migrate StringTable only when the runtime representation can preserve UTF-8 translations; until then keep its explicit compatibility import and current hash/lookup semantics.

Exit criteria:
- Every migrated source file has an encoding declaration and a fixture from pinned resources.
- Valid UTF-8 is validated; malformed input fails predictably.
- Pinned English UTF-16 LE `Assets/lang0` resources and Russian CP1251 resources remain on their existing legacy paths until their consumers are migrated explicitly; UTF-16 LE keymaps remain a separate input family.
- Translation hash inputs, token expansion order, placeholder behavior, and fallback to original expanded text remain unchanged.

#### Phase 7 — Define and implement persistence compatibility separately

Work:
- Preserve the exact layout and interpretation of existing save formats and legacy fields.
- Decide how newly written Unicode user names are stored: a versioned field/chunk or a new save format, not a silent reinterpretation of existing byte fields.
- Keep old-save reading and writing compatibility requirements explicit; test original-game interoperability where required.
- Review P64X chunk ordering and the existing fight-chunk patcher before adding an extension chunk.
- Keep NiStream C strings, FxText binary records, fixed-size engine fields, and filesystem save names field-specific; do not globally convert them.

Exit criteria:
- Golden old saves load unchanged.
- New-format saves round-trip Unicode names losslessly.
- Old and new readers have explicit behavior and version detection.
- Binary layout, chunk ordering, and patch offsets are covered by regression tests.

#### Phase 8 — Retire legacy adapters only after usage is proven absent

Work:
- Search the whole repository and runtime call graph for remaining CP1251, wide CRT, byte-glyph, and legacy TextFileStream consumers.
- Remove or isolate obsolete adapters only where no shipped asset or external interface still depends on them.
- Keep compatibility code for old saves and assets for as long as compatibility is a project requirement.

Exit criteria:
- A documented call-site inventory shows no remaining migrated-text consumer depends on CP1251 by accident.
- Legacy code remains only at named compatibility boundaries.
- CI and resource compatibility tests pass on all supported platforms.

### 14.6. Prioritized regression strategy

The test suite should grow in layers, with byte-for-byte compatibility tests preceding any representation change.

| Priority | Test layer | Required cases |
|---|---|---|
| P0 | Golden compatibility | Existing save files, FPK/resource names and hashes, .pse, .STR, legacy .fnt, pinned English UTF-16 LE `Assets/lang0` text/INI resources, UTF-16 LE keymaps, Russian CP1251 overlays |
| P0 | Core encoding and memory safety | Strict UTF-8 valid/invalid sequences; exact output sizing; bounded formatting; truncation at valid UTF-8 boundaries; odd/short UTF-16 reads |
| P1 | String/API contract | Byte APIs remain byte APIs; UTF-8 scalar iteration/slicing; Ё/ё, accented Latin, supplementary-plane and malformed sequences; narrow/wide conversion policy |
| P1 | Reader/import | Explicit format declarations; UTF-8 BOM/no-BOM; UTF-16 LE; CP1251; ASCII; mismatched BOM; NUL and line-ending behavior; exact resource fixtures |
| P1 | Font/layout | Legacy and new font formats; glyph coverage; wrapping/ellipsis/clipping; Pedia alphabet and markup offsets; long localized lines |
| P1 | Input/editing | SDL UTF-8 text events, IME composition, Windows committed text, cursor and delete boundaries, length limits |
| P1 | Localization | Static/dynamic catalogue lookup, source-less hash coverage, token expansion order, placeholder multisets, overlay fallback, deterministic hash fixtures |
| P1 | Persistence | Old-save load, new Unicode round-trip, fixed-size field boundaries, P64X ordering, original-format compatibility |
| P2 | End-to-end | English baseline, Russian overlay, mixed Latin/Cyrillic names, long Pedia article, subtitles, credits, keymap loading, save/load after text edits |

Run relevant tests on Linux and native Windows wherever the code paths differ (especially CRT %S, locale/ACP, filesystem paths, and text input). A Linux-only green build is not sufficient evidence for Windows conversion behavior.

### 14.7. Initial language and feature scope

The audits support an incremental first target rather than an unbounded “all Unicode” promise.

Recommended first-release scope:
- English and Russian display and input, including Ё/ё.
- The Latin characters and diacritics actually present in supported resources and user-facing names.
- Required punctuation and typographic marks present in the audited assets.
- Lossless storage of supported user-entered names.
- Code-point-aware rendering and safe editing boundaries; grapheme-aware editing wherever combining sequences are accepted.

Explicitly out of the first scope unless a concrete requirement is identified:
- Full bidirectional layout and complex-script shaping.
- Universal glyph coverage for all Unicode.
- UTF-32 file import.
- UTF-16 BE import when no real project resource requires it.
- Automatic conversion of binary resources and identifiers.

The exact glyph list must be generated from the real resource corpus and confirmed against intended user-input requirements before creating atlases.

### 14.8. Historical implementation decisions

> This table records the design checkpoint from the planning stage before PRs #84–#101. It is retained to preserve the original reasoning, not as a list of decisions that still block implementation. Current status and remaining platform/consumer-specific gaps are in §20.

| Decision | Recommended default | Why it matters |
|---|---|---|
| Canonical representation for new user-visible runtime text | UTF-8 through an explicit type/API, coexisting with legacy String during migration | Prevents accidental mixing of UTF-8, CP1251, and identifiers |
| %S and narrow/wide CRT conversions | Preserve legacy behavior for legacy callers; use explicit named conversions for new UTF-8 paths | Avoids changing every existing call site and size assumptions at once |
| Malformed UTF-8 | Reject at import/input boundaries; never silently pass malformed text to rendering | Prevents corrupted text and invalid byte-boundary operations |
| Unsupported Unicode scalar in legacy CP1251 output | Explicit failure or documented replacement at that specific boundary; never silently fold persisted user text | Keeps lossy compatibility behavior constrained |
| User text comparison and normalization | Preserve stored spelling; define deterministic comparison per use; no implicit normalization | Avoids changing names and save data |
| Case-insensitive identifiers vs display text | Keep ASCII identifier comparisons byte-defined; use an explicit Unicode policy only for user-visible text | Avoids locale-dependent CRT behavior |
| Editing unit | Grapheme clusters for cursor/delete when combining sequences are accepted; otherwise document the supported subset | Prevents Backspace from leaving detached combining marks |
| Font resource format | Add a versioned Unicode-capable format and retain the legacy loader | Existing .fnt format has byte keys and no safe in-place Unicode migration |
| Initial glyph coverage | English + Russian including Ё/ё, then real Latin diacritics and punctuation found in assets | Converts vague “Unicode support” into testable acceptance criteria |
| Text-file encoding | Explicit declaration per source family; initially support only formats actually present (UTF-8, UTF-16 LE, CP1251, ASCII) | Avoids guessing and fixes current detector ambiguity |
| Save-game Unicode | Preserve old layouts; use versioned new fields/chunks for new Unicode text | Prevents old save corruption and lossy user-name storage |
| Case mapping/library dependency | Decide based on actual language requirements; do not add ICU or full shaping dependencies without demonstrated need | Keeps initial implementation proportional |
| Source-less localization entries | Keep fallback behavior; track 12,852 static translations lacking source text as a separate data-quality task | They cannot be fully checked for semantic/placeholder parity without source strings |

Historical implementation gate: the first seven high-impact decisions were intended to be settled before production migration. The subsequent PR series implemented the foundations and first consumers. The defaults in this table are preserved as the recommendations made at that checkpoint; they were not all adopted unchanged. Current implementation decisions, explicit exceptions, and remaining requirements are recorded in §20. In particular, §20.6—not this historical recommendation table—is the authoritative invariant list for the remaining work.

### 14.9. Historical work packages

The four read-only revalidation packages listed in the original plan were completed and recorded in §§15–18. This section is retained as a historical record of how the plan moved from audit to implementation.

The current implementation work and active dependencies are no longer the revalidation tasks listed below. They are tracked in §20:
- typed UTF-8 token/placeholder formatting;
- TextFileStream short-read and malformed-encoding safety;
- explicit UTF-8 loading of the remaining game name tables;
- migration ledger and integration criteria.

Do not re-open the historical audits as a prerequisite for these bounded implementation tasks.

### 14.10. Historical completion gate

> **Historical checklist:** restored from the original audit text at the `c0a4d94` baseline. This records the gate that was used to move from audit to implementation; it is not a new blocker for the already-started migration.

The architecture was considered ready to move from planning to implementation only when:
- Current-main source revalidation is recorded for font/render/input (§15), String/TextFileStream (§16), localization (§17), and save/binary serialization (§18); remaining gaps are explicitly limited to external/runtime fixtures, full call-site/resource reachability, and cross-platform checks.
- Representation, encoding, %S, invalid-input, text-unit, font-scope, and save-version decisions are documented.
- Golden fixtures exist for old resources and old saves.
- P0 tests pass before the first production migration change.
- The first consumer group is selected and has a measurable acceptance checklist.
- Implementation is split into small consumer-focused PRs with compatibility and regression checks.

Until then, keep this section as the planning baseline and do not treat phase ordering as permission to begin a broad rewrite.

The checklist above is retained as historical evidence. The migration has since moved beyond the planning gate. Current implementation prerequisites and sequencing are maintained in §20.4–§20.6. The project-wide invariants for remaining work are §20.6. More precisely: §14.4 records the original cross-audit invariants; §20.6 is their current operative form. §§14.2–14.7 preserve the historical proposed architecture and phases. §14.8 preserves a recommendation checkpoint only: its rows are not blanket-adopted decisions, and any item not restated in §20 must not be treated as an active requirement.

## 15. Current-main revalidation: font/rendering and text input

**Revalidation report received:** read-only source audit against main `c0a4d94c4c967ed23c275f7974c677265fa2eb77`, compared with the earlier `f5c5e451829d5e03be512a3a3f4a9cc7132b8471` report baseline. Resource submodule pointer was confirmed to match `9670b872380232611887a65837e1841314b07fe7`.

The auditor confirmed that the relevant production files (`FFont.cpp/.h`, `TextWrap.cpp`, `SdlHost.cpp`, `Input.cpp`, and `NewGame.cpp`) had not changed between the two main commits. The four intervening commits add UTF-8 primitives/CP1251 compatibility and update StringTable-related code; they do not integrate UTF-8 into font rendering or the active text-input path. The current-main findings below nevertheless come from reinspection at `c0a4d94`, not merely from assuming that unchanged files preserve old conclusions.

### 15.1. Font/render path — confirmed current

The verified main rendering path is:

```text
String::m_chars / g_strBuffer
    -> DrawHudText(const char*)
    -> optional FFont::WrapText
    -> FFontText cache/build
    -> BuildFontText
    -> GetGlyph
    -> AddQuad / NiTriShape
```

Important source locations:
- `src/render/HudDraw.cpp:205-285` — `DrawHudText`, C-string length and cache/wrap flow.
- `src/ui/FFont.cpp:339-435` — `BuildFontText`.
- `src/ui/FFont.cpp:437-558` — measurement and wrapping.
- `src/ui/FFont.cpp:865-905` — `FFontText::SetText` rebuild path.
- `src/ui/FFont.cpp:339-762` — byte-oriented build, measurement, wrapping, glyph counting, visible text, and markup processing.

**Current finding:** the visible-text path is still byte-oriented. A UTF-8 multibyte sequence is consumed as multiple `char` values, rather than decoded into one Unicode scalar before lookup and layout.

### 15.2. Glyph-map correction

The old report's shorthand that glyph-map keys themselves are one byte was technically imprecise.

Current declarations:
- `src/ui/FFont.h:24-37`: `FontGlyphMap` is keyed by `unsigned short`.
- `src/ui/FFont.h:66-72`: `GetGlyph(char)` casts its argument to `unsigned char` before lookup.

Therefore:
- The map container can store 16-bit keys.
- The public lookup path still only requests values in the `0x00-0xFF` range.
- Passing a scalar such as U+4E2D through the `char` interface loses its high bits; the current test demonstrates U+4E2D becoming lookup key `0x2D` ('-').

**Status of old claim "glyph IDs are one-byte type": changed/superseded.**  
**Status of practical finding "current resources and lookup path are byte-limited": confirmed-current.**

A Unicode implementation must change the character iteration and API contract, not just widen the map key. For full scalar coverage the key should represent Unicode scalar values (for example `uint32_t`), while invalid scalar values must be rejected before lookup.

### 15.3. Font files and actual font coverage

The legacy `.fnt` format remains unversioned:
- No magic/version field distinguishes it from a future format.
- It stores a count, 16-bit glyph identifiers, font dimensions/line height, and six-float glyph records.
- The audited file size contract is `40 + 26 * count`.
- Existing files must continue to load through a legacy loader.

The five active fonts identified from production loading paths are:
- `NewFontWithButtons_150.fnt` — main HUD/world text.
- `capt kidd 30pt.fnt` and `capt kidd 48pt.fnt` — menus.
- `piratesHand.fnt` — handwritten/menu text.
- `signupfont_48pt.fnt` — character creation and credits.

Each has a Russian replacement under `localization/ru` (font and matching DDS atlas). The current report distinguishes these active resources from other font files present in the resource tree but not identified as part of the active set.

All five Russian font tables were inspected as binary data. Each has 186 glyph IDs, all within `0x00-0xFF`; none has Unicode U+0401/U+0451 or CP1251 byte slots `0xA8/0xB8` for Ё/ё. The glyph art for Russian letters is present in legacy CP1251 byte positions (for example, byte `0xC0` maps to the Russian А glyph), not in Unicode scalar positions.

The old conclusion that Russian replacement atlases have no Cyrillic at all is **incorrect**: they do contain the Cyrillic glyph artwork, but in the legacy byte layout.

The old conclusion that no font contains any European diacritics is **changed/superseded**: base English atlases have part of Latin-1 coverage, while Russian replacements reuse some corresponding byte positions for CP1251 Cyrillic. Coverage must be specified per locale and atlas; it cannot be assumed to be the union of CP1252 and CP1251.

The README for the Russian overlay documents the lack of separate Ё/ё and typographic dash glyphs and the current normalizations to Е/е and ASCII hyphen. The current report also notes a repeated glyph ID `0x8C` in the five Russian tables. Existing tests characterize this duplicate but do not establish which record should be canonical in a new format.

Missing-glyph fallback to `?` remains in `BuildFontText`, `MeasureText`, and `WrapText` (`FFont.cpp:397-403`, `467-471`, `526-530`). It is only safe if the font itself has a valid `?` entry; the reported current active fonts do. The audited lookup/count helpers do not all apply fallback identically.

### 15.4. Layout and truncation contracts

The report confirms that these routines use byte iteration or byte offsets:
- `BuildFontText`
- `MeasureText` and `MeasureTextHeight`
- `WrapText` in `FFont.cpp`
- `CountGlyphs`
- `VisibleCharacters`
- `ParseMarkup`

There are two distinct wrapping systems and both matter:
- `FFont::WrapText` lives in `src/ui/FFont.cpp` and is part of font/layout behavior.
- `WordWrap` and visible-text truncation live in `src/core/TextWrap.cpp`.

The latter has byte-based deletion/truncation and the legacy single-byte ellipsis `0x85`. It must not be treated as UTF-8 U+2026. A migrated text path needs one coherent offset/measurement contract across both wrappers, clipping, visible-character counting, markup ranges, and rendering.

### 15.5. Active name-input paths

Keyboard entry for player and ship names goes through:

```text
SDL / Windows messages
    -> Input message filtering
    -> g_lastCharTyped / g_lastVKeyPressed
    -> GetRawInput / GetInput("Menu")
    -> NewGame::EnterPlayerName / EnterShipName
    -> String
```

The previous audit's statement that `NewGame.cpp` directly reads `g_lastCharTyped` is **changed/superseded**. It receives input through `GetInput`; `GetRawInput` is the intermediate layer that transfers the global typed character.

In `NewGame.cpp`:
- Player and ship name entry use a narrow `String`.
- Accepted characters are filtered through narrow `isalnum((unsigned char)key)` plus space.
- The maximum `s_nameMaxLength` is 25, currently measured with `String::Length()` (bytes).
- Backspace and `TrimNameToFit` remove the final byte/element using `Left(length - 1)` or `Delete(length - 1, 1)`.
- There is no full cursor-based editor with insertion at arbitrary positions, selection, Home/End, or left/right cursor movement in this active name-entry flow.

**Current finding:** even a correctly decoded UTF-8 input event would be corrupted or rejected by the existing narrow filter, byte length limit, and byte-based deletion/truncation.

### 15.6. SDL text-input behavior — confirmed current

SDL physical key events and committed text input are separate paths. During a `TextEntryScope`, the platform starts SDL text input. The active event handling in `src/platform/SdlHost.cpp:348-409` processes `SDL_EVENT_TEXT_INPUT` with a custom partial decoder.

Observed source behavior:
- ASCII is passed through.
- Two-byte sequences are decoded to a numeric value, but values above `0xFF` are discarded; this removes Cyrillic.
- Three- and four-byte sequences are replaced by `?`.
- The implementation accepts some malformed two-byte lead bytes (including `0xC0` and `0xC1`), so it is not equivalent to the strict shared UTF-8 decoder.
- `SDL_EVENT_TEXT_EDITING` is not handled by the game input event path.

`TextEntryScope` starts/stops SDL text input and tracks nested scopes (`src/ui/NamePicker.cpp:21-52`, `src/platform/SdlHost.cpp:724-780`), but starting text input does not itself implement composition/preedit handling.

**Current finding:** SDL committed text input does not support Cyrillic or general UTF-8; the game also has no own composition/preedit representation in this path.

### 15.7. Windows text input and IME — refined conclusion

The current Windows application path registers and creates an ANSI window (`RegisterClassExA` / `CreateWindowExA` in `Application.cpp:546-614`), dispatches ANSI messages, and routes `WM_CHAR` through the input layer. The manifest does not declare an explicit `activeCodePage`; the project notes that legacy strings follow the process/system ANSI code page.

Therefore `WM_CHAR` is not a stable UTF-8/Unicode scalar contract and can vary with the Windows ANSI code page.

The previous blanket statement that "Windows IME composition is not handled" needs refinement:
- The game has no dedicated `WM_IME_COMPOSITION` handler or Unicode composition buffer in its own input layer.
- Unhandled messages reach `DefWindowProcA`, so standard Windows IME processing is not proven to be disabled.
- The audit did not reproduce committed IME text across system configurations; it must not claim either universal failure or complete correctness.

**Current finding:** Windows input lacks a project-defined Unicode text contract. Native IME behavior through the default window procedure remains an external OS path and requires platform testing if retained.

### 15.8. Gamepad name entry and inactive widgets

The active gamepad name-entry path is `NamePicker`, not `NameKeyboard`. `NamePicker` is used by the NewGame flow and supplies:
- A-Z
- 0-9
- space
- Delete/Backspace
- Done

This is an active ASCII-only input surface. It requires a separate product decision for localized gamepad name entry; fixing SDL keyboard decoding will not expand its character set.

`FxEditBox` is not the active player/ship name editor; its header says the game does not create it. Its editing implementation is also byte-oriented, but should not be migrated as a substitute for the real NewGame flow.

`NameKeyboard.cpp` is an older ASCII-oriented path and was not found in the active NewGame name-entry call chain. Do not select either inactive widget as the migration target.

### 15.9. Existing tests and CI evidence

The current baseline has production-linked characterization coverage:
- `tests/test_ffont_load.py` — loads the Russian font tables and checks basic metrics/glyph counts.
- `tests/test_font_text_contracts.py` — inspects font tables and compiles harness coverage around production FFont behavior, including byte-oriented lookup, measurement, fallback, wrapping, markup, and geometry.
- `tests/test_text_wrap_contracts.py` — characterizes text wrapping/truncation contracts, including byte-boundary UTF-8 behavior and legacy ellipsis.
- `tests/test_utf8_primitives.py` — tests strict scalar decoding/encoding and malformed UTF-8 handling, but not integration into FFont or input.
- `tests/test_cp1251_compat.py` and `tests/test_string_class.py` — verify compatibility and byte-oriented String behavior.
- Keymap tests cover keyboard binding syntax/layout, not Unicode user text entry.

Some existing tests intentionally preserve current limitations as characterization tests. Those assertions will need a planned transition when the migrated text API and renderer replace the byte behavior; otherwise, the tests will accidentally enforce the legacy behavior.

Missing integration coverage includes SDL 1/2/3/4-byte text input and malformed sequences, SDL composition start/update/commit/cancel, Windows ACP independence and IME result, NewGame end-to-end keyboard/gamepad entry, byte-safe cursor/delete/length/width handling, localized NamePicker behavior, lossless save/load of names, and a real visual test of Unicode glyph rendering against the actual atlases.

The auditor reports that GitHub Actions run [#111](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/51241207910) for `c0a4d94` passed Python tests, localization validation, Russian catalogue/font validation, Linux build, and CTest. This was an existing CI run; the auditor did not claim a new local run or a new visual GPU integration test.

### 15.10. Revalidation status and migration implications

| Earlier statement | Status after current-main revalidation | Correct interpretation |
|---|---|---|
| Glyph IDs are intrinsically a one-byte key type | changed/superseded | Container key is `unsigned short`; `GetGlyph(char)` and the current resources remain byte-limited |
| Renderer iterates text through `char` | confirmed-current | Build, measure, wrap, count, visible-text, and markup paths are byte-oriented |
| `.fnt` has no version/magic | confirmed-current | Keep legacy loader; introduce a distinguishable versioned Unicode format |
| Russian font replacements contain no Cyrillic artwork | incorrect | They contain Cyrillic in CP1251 byte slots |
| Russian font replacements lack Ё/ё | confirmed-current | Neither Unicode IDs nor CP1251 slots A8/B8 are present |
| No shipped font has European diacritics | changed/superseded | Some base English atlases include Latin-1; Russian replacement coverage differs |
| SDL drops general UTF-8 | confirmed-current | Two-byte code points above FF are discarded; three/four-byte sequences become '?' |
| SDL composition event is handled | not present in the audited path | No SDL_EVENT_TEXT_EDITING branch |
| Windows IME is completely disabled | changed/superseded | No game-owned IME composition editor; default OS processing is still possible |
| NewGame directly reads g_lastCharTyped | changed/superseded | GetInput/GetRawInput is the real intermediate input path |
| FxEditBox and NameKeyboard are the active name editor | incorrect for NewGame | Keyboard uses NewGame/Input; gamepad uses NamePicker |

Migration implications:
1. Preserve the active resource glyph layout until a versioned replacement format and new atlases are ready.
2. Do not widen only `GetGlyph`; migrate iteration, measure, wrap, visible text, markup offsets, truncation, and glyph lookup as one rendering contract.
3. Define initial glyph coverage separately for English and Russian; include Ё/ё and the actual Latin diacritics required by assets/user input.
4. Use the same explicit UTF-8 text representation for SDL and Windows committed text; keep physical key commands separate.
5. Update the active `NewGame` editor and `NamePicker`; do not spend the migration effort on inactive FxEditBox/NameKeyboard paths.
6. Make name limits and cursor/delete behavior operate on the selected text unit, and verify lossless persistence separately.
7. Keep existing byte-oriented characterization tests until their replacement tests are ready, then deliberately update expectations as each consumer migrates.

Useful current-main links:
- [Font/render and input revalidation baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/c0a4d94c4c967ed23c275f7974c677265fa2eb77)
- [Earlier font/input audit baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux/commit/f5c5e451829d5e03be512a3a3f4a9cc7132b8471)
- [Pinned resources baseline](https://github.com/knightofflamingsword-beep/pirates-archlinux-resources/commit/9670b872380232611887a65837e1841314b07fe7)
- [Reported CI run #111](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/51241207910)


## 16. Current-main revalidation: String/WideString and TextFileStream

**Revalidation report received:** read-only audit against main `c0a4d94c4c967ed23c275f7974c677265fa2eb77`, compared with the earlier `448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6` baseline. The resources baseline remains `9670b872380232611887a65837e1841314b07fe7`. The current `main` ref was also checked while integrating this report and still pointed to `c0a4d94`; PR #81 is based on that same commit.

The auditor verified that all three relevant commits exist and that `448b6a9` and PR #79 merge commit `2652aaf` are ancestors of `c0a4d94`. The report states that exactly two commits separate `448b6a9` from the target baseline and exactly one commit follows the PR #79 merge. PR #79 is closed and merged. The report attributes the runtime-independent change after PR #79 to documentation; the only production change from PR #79 in this scope is the shared decoder used by StringTable.

### 16.1. String and WideString semantics — confirmed current

The core legacy contract is unchanged:
- `String` stores bytes. Length, capacity, slicing, insertion, deletion and indexing operate on bytes; a UTF-8 multibyte scalar can be split by ordinary string operations.
- `WideString` stores 16-bit UTF-16 code units in the target Windows and Linux ABIs. Its operations count/index code units, not Unicode scalar values; a surrogate pair occupies two positions and can be split.
- Linux uses `-fshort-wchar` and project-owned CRT shims because the host glibc ABI expects 32-bit `wchar_t`. This provides a 16-bit storage ABI, not Unicode-aware string semantics.

Current source references:
- [String.h](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/String.h#L20-L224)
- [Linux CMake configuration](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/linux/CMakeLists.txt#L45-L52)
- [String.cpp narrow/wide assignment](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/String.cpp#L765-L776)
- [CRT CP1251 conversion](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/linux/winshim/crt.cpp#L512-L560)

The actual Linux conversion boundary remains CP1251:
- Wide-to-narrow conversion maps each wide code unit to one CP1251-compatible byte or to `?` when it is not representable.
- Narrow-to-wide conversion maps each CP1251 byte to one wide code unit.
- Supplementary characters represented by UTF-16 surrogate pairs are processed as two independent units and become `??` in the legacy lossy conversion.
- This differs from `Cp1251::EncodeCodePoint`, which reports failure for unsupported scalars and applies only its documented compatibility normalizations (including Ё/ё and selected dashes). These two APIs are not interchangeable.

Native Windows uses system CRT conversion and the process ANSI code page/locale; the project does not establish one mandatory ACP. The report classifies the exact Windows behavior for arbitrary ACPs as unresolved without a Windows runtime test.

### 16.2. Formatter and buffer-safety findings

The report confirms that `String::FormatV` estimates output size before calling an unbounded formatting path. The estimate for wide `%S` uses `wcslen`, while the formatter writes through a shim path that is not given the actual String allocation capacity.

The risk differs by conversion:
- **Current Linux CP1251 path:** UTF-8-expansion overflow is not present today because the legacy conversion emits at most one byte per UTF-16 code unit (or `?`).
- **Native Windows:** safety under an arbitrary multibyte ACP is unresolved; there is no project-enforced ACP or Windows runtime result in this audit.
- **Future UTF-8 `%S`:** retaining the current estimate would be unsafe. For example, 16 copies of a two-byte-in-UTF-8 BMP scalar require 32 payload bytes plus NUL, while the current estimate is 16 code units and the rounded allocation is still too small. The formatter receives no effective bound that would stop the write.

Two additional formatter sizing defects are independent of UTF-8:
1. The estimator does not cover every conversion handled by the formatter, including `%F` and `%a/%A`; the report identifies `String::Format("%F", 1.0)` as a case where an empty-string allocation can be followed by a longer write.
2. Negative dynamic width such as `%*s` is treated as a negative reservation by the estimator, while CRT formatting uses the corresponding positive field width for left alignment.

The audit also found a locale inconsistency: a comment says numeric formatting is under the C locale, but the code switches `LC_CTYPE`, while `snprintf` numeric formatting depends on `LC_NUMERIC`. The switch uses process-global `setlocale` and is not protected against concurrent formatting. These are legacy formatter correctness/thread-safety issues, not consequences of UTF-8.

Sources:
- [String::FormatV](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/String.cpp#L504-L663)
- [FormatMicrosoft](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/linux/winshim/crt.cpp#L856-L997)
- [PiratesVsprintf](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/linux/winshim/crt.cpp#L1001-L1014)
- [WideString::FormatV and LocaleSwitch](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/String.cpp#L914-L1124)

### 16.3. Corrected English resource encoding inventory

The previous revalidation that classified the English files under the pinned resources tree as UTF-8 with BOM was incorrect. The pinned resources commit `9670b872380232611887a65837e1841314b07fe7` contains UTF-16 LE files with a `FF FE` BOM. This is confirmed for all four English name-table files used by Package C:

| Resource | Size | Observed format |
|---|---:|---|
| `citynames_enu.txt` | 1,404 B | UTF-16 LE BOM (`FF FE`) |
| `location_names_enu.txt` | 4,534 B | UTF-16 LE BOM (`FF FE`) |
| `piratenames_enu.txt` | 2,100 B | UTF-16 LE BOM (`FF FE`) |
| `shipnames_enu.txt` | 19,406 B | UTF-16 LE BOM (`FF FE`) |

The other inspected `.txt` and `.ini` resources in `Assets/lang0/`, including credits, opening subtitles, Pirateopedia and the English INI resources, also begin with `FF FE`. The pinned `Assets/Pak/text.ini` is a separate file: it has no BOM and its contents are ASCII-only. Do not classify it as UTF-8-BOM based on the language.

For the English name tables, `TextFileStream` recognizes `FF FE` and selects its wide mode. `NameTables::ReadNameLine` continues through `ReadLineWide` and the existing CRT narrowing behavior when filling byte-oriented `NameRecord::text`; Package C must preserve that route for English US and Canadian English. It must not send the English files to `ReadUtf8TextAsset`, and this package does not require a new strict UTF-16 LE reader. If a future task needs strict UTF-16 import, specify it separately with even-length validation and surrogate-pair validation.

This inventory applies to the exact pinned resources snapshot only. A player's installed FPK/resources may differ; verify those bytes independently before changing or replacing the compatibility path. The `dist/KeyMap_Vim.ini` resource remains a separate UTF-8-BOM case; `dist/KeyMap_WASD.ini` remains UTF-16 LE with BOM.


### 16.4. TextFileStream — confirmed current and additional defects

The report confirms that `TextFileStream`, `FileStream`, and `AssetIndex` were unchanged between the earlier baseline and `c0a4d94`. The current behavior remains a two-mode byte/wide-buffer reader, not a Unicode decoder.

Key behaviors:
- UTF-8 with BOM: narrow mode, skips three bytes under `PIRATES_BUGFIX`, preserves remaining bytes without validation or decoding.
- UTF-8 without BOM: narrow mode, preserves bytes without validation.
- UTF-16 LE: wide mode; works for the little-endian 16-bit representation.
- UTF-16 BE: wide mode without byte swapping.
- UTF-32 LE: matches the UTF-16 LE prefix first, skips only two BOM bytes, and then reads the remainder as 16-bit units.
- UTF-32 BE: skips its four-byte BOM but still reads payload as 16-bit units.
- CP1251 and other 8-bit no-BOM formats are indistinguishable to the reader.
- In a non-`PIRATES_BUGFIX` build, UTF-8 BOM handling differs and may interpret UTF-8 bytes as wide units.

The most important additional short-read finding is that `LoadText` ignores the actual byte count returned by the raw read and sets the String length to the requested size. A truncated read can therefore expose uninitialized tail bytes instead of returning an error.

A particularly severe edge case is a UTF-16 LE file consisting of BOM plus one remaining byte (for example `FF FE 41`). The wide-unit count becomes zero, while the raw read still writes one byte through the shared empty-string buffer returned for a zero-sized allocation. The auditor concludes that this can corrupt the shared empty buffer used by later string operations. Odd trailing bytes in larger files are also not handled as an explicit error. The safe policy for malformed UTF-16 input is to reject it rather than continue with an incomplete code unit.

Other confirmed behavior and risks:
- UTF-16 surrogate pairs are not validated or combined.
- Embedded NUL can be read from raw buffers, but C-string-based search/line APIs stop at the first NUL; NUL handling is not a consistent length-delimited contract.
- LF and CRLF are recognized; CR-only is not a line separator. Writers add CRLF.
- Narrow seek/length values use bytes; wide values use 16-bit code units. FileStream offsets themselves are byte offsets.
- Wide writing does not automatically emit a BOM. A newly written wide file may be reopened as narrow; UTF-16 BE is not byte-swapped.
- FileStream caches its file length on open but does not update that length on write, so TextFileStream length queries in write mode can be stale.
- `ReadLineNarrow` reports a wide code-unit count, not necessarily the byte length of its converted narrow result.

Sources:
- [TextFile.cpp — BOM detection and loading](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/TextFile.cpp#L91-L194)
- [TextFile.cpp — line and character APIs](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/TextFile.cpp#L197-L426)
- [FileStream.cpp](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/FileStream.cpp#L42-L78)
- [FileStream write](https://github.com/knightofflamingsword-beep/pirates-archlinux/blob/c0a4d94c4c967ed23c275f7974c677265fa2eb77/src/core/FileStream.cpp#L157-L170)

### 16.5. Consumers and data boundaries

The active TextFileStream consumers include IniFile/TextFormatter, NameTables, Pedia, credits, opening subtitles, CsvTable, and terrain text readers. The inspected English `Assets/lang0/` resources enter wide mode because they carry a UTF-16 LE BOM; the name-table path uses `ReadLineWide` and its existing CRT narrowing behavior. Russian overlays enter the narrow interface as CP1251 bytes. These paths still lack a single explicit per-source encoding type at every consumer.

Not all text uses TextFileStream:
- StringTable reads TSV as raw bytes and follows its own UTF-8 decode plus CP1251 compatibility conversion path.
- Controller metadata uses a separate JSON reader.
- Font, .STR, FPK, save-game and other binary resources remain binary contracts and are not generic text input.

### 16.6. PR #79 — limited StringTable impact confirmed

The report confirms that PR #79 (`2652aafb86fd52621cdc445b8f03fa15b1489471`) replaced StringTable's local UTF-8 sequence decoder with the shared `Utf8::DecodeNext` implementation. It also linked the production UTF-8 implementation into relevant harnesses and documented the compatibility boundary.

It did **not** change:
- String or WideString;
- TextFileStream or FileStream;
- font rendering or text input;
- binary STBL reading;
- TSV structure or hash parsing/lookup;
- the CP1251 runtime boundary for imported catalogue translations.

The current TSV path remains hash → catalogue lookup → CP1251 translation bytes. The PR unified decoding code; it did not make UTF-8 the runtime text representation.

### 16.7. Test evidence and coverage limits

The report found an existing successful GitHub Actions run #111 for exact baseline `c0a4d94`: [workflow run #111](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/51241207910). The reported successful jobs include tool tests, localization tests, Russian catalogue validation, Linux build and native CTest. This was an existing CI run, not a new local run performed for this audit.

The report did not run tests locally. It reviewed the current test harnesses and noted these limitations:
- `test_string_wide_16.py` compiles production String/formatter code but substitutes ASCII-only CP1251 mapping stubs, so it does not verify real Russian conversion or surrogate behavior.
- `test_text_encoding.py` tests production detector/method fragments with in-memory stream fixtures, but does not cover actual archive/OS short-read paths.
- `test_runtime_text_encoding.py` validates Russian runtime files but not the external English resources repository.
- The current CI sparse checkout does not provide the external resources tree, so the pinned English source files are not covered by that workflow.

### 16.8. Corrected and confirmed earlier findings

| Earlier conclusion | Current status | Corrected interpretation |
|---|---|---|
| Original English `Assets/lang0` text files are UTF-16 LE | **Confirmed by the pinned resource recheck** | The inspected `.txt` and `.ini` resources begin with `FF FE`; `TextFileStream` selects wide mode |
| Original English `Assets/lang0` text files are UTF-8 with BOM | **Incorrect; superseded** | The four name-table files and other inspected text/INI files are UTF-16 LE with BOM, not UTF-8 |
| NameTables/Pedia/Credits receive raw UTF-8 bytes from those English files | **Incorrect; superseded** | The pinned files enter `TextFileStream` wide mode; each consumer retains its existing wide-read and conversion behavior. `NameTables::ReadNameLine` uses `ReadLineWide` plus CRT narrowing. |
| String is byte-oriented | **Confirmed current** | Length and ordinary editing/indexing operations use bytes |
| WideString is a Unicode scalar string | **Incorrect** | It is a sequence of 16-bit code units; surrogate pairs remain two units |
| Linux legacy wide/narrow conversion is lossless | **Incorrect** | Unrepresentable code units become question marks |
| Current Linux CP1251 %S conversion expands beyond wcslen | **Incorrect** | It emits at most one byte per code unit; UTF-8 future conversion would expand |
| String::FormatV sizing is sufficient for all formatter conversions | **Incorrect** | %F, %a/%A and negative dynamic width expose independent underestimation cases |
| TextFileStream validates and decodes UTF-8 | **Incorrect** | It strips a BOM when configured and preserves bytes; it does not validate/decode |
| TextFileStream fully handles short reads and malformed UTF-16 | **Incorrect** | Short reads and odd/truncated UTF-16 have unsafe behavior, including the zero-length shared-buffer case |
| PR #79 migrated StringTable to UTF-8 runtime text | **Incorrect** | It shared the decoder; the CP1251 result boundary remains |

### 16.9. Work remaining and recommended separation

The String/WideString and TextFileStream current-main revalidation package is complete. Its findings do not authorize a broad UTF-8 implementation.

Separate follow-up work remains:
1. **Formatter hardening:** add production-backed tests and bounded/exact output sizing for all supported conversions, including `%F`, `%a/%A`, negative dynamic width and any future wide-to-UTF-8 conversion.
2. **TextFileStream safety:** check raw read counts, reject odd/truncated UTF-16, avoid writing through shared empty buffers, and define explicit behavior for BOM, endianness and write/reopen.
3. **Runtime resource fixtures:** add tests for the pinned English UTF-16 LE `Assets/lang0` resources and Russian CP1251 overlays through actual consumers.
4. **Separate Windows verification:** establish the native CRT behavior under a defined ACP or make the project contract independent of ACP.

These are candidate implementation/hardening packages, not changes made by this audit. Serialization and localization remain the other current-main audit-closure tasks.


## 17. Current-main localization revalidation and catalogue integrity

**Revalidation report received:** read-only source audit against main c0a4d94c4c967ed23c275f7974c677265fa2eb77, compared with the earlier localization baseline 448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6. The pinned resources revision is 9670b872380232611887a65837e1841314b07fe7.

**Work completed for this section:** source/runtime-path review, re-reading the exact current-main TSV blobs, independent record/hash checks, and scanning all nine pinned package manifests. No project files, tests, resources, branches or commits were modified. The submitted auditor could not run tests in its environment; no new local test run is claimed here.

### 17.1. Revisions and change scope

The current main remains c0a4d94; the resources submodule remains pinned at 9670b872. Comparing 448b6a9 to c0a4d94 shows only four changed paths:
- src/core/StringTable.cpp;
- tests/test_string_catalogue_runtime.py;
- docs/testing-baseline.md;
- docs/utf8-migration-audit.md.

The localization data files, src/core/TextFormat.cpp, and the overlay's runtime files did not change in that range. PR #79 (2652aafb86fd52621cdc445b8f03fa15b1489471) accounts for the StringTable/test change; the following c0a4d94 commit only added the audit documentation.

The document header metadata had a mistyped character in the 448b6a9 SHA; it is corrected in this update.

### 17.2. Current language selection and overlay behavior

The source review confirms the following path in TextFormat.cpp:

1. SelectDefaultLanguage maps the system language to a game language ID.
2. It mounts the language's loose-file overlay before checking the string table.
3. HasStringTable returns true when the localization directory exists, even if its STR/TSV table is absent. The source comment explicitly allows a locale to provide text.ini and loose text files without a compiled string table.
4. SetLanguage opens the selected table if present. If opening fails, it clears the active table (g_pStringTable = NULL); it does not unmount the already mounted loose-file overlay.

This allows a mixed state: localized loose resources can remain active while code-embedded strings fall back to their original expanded text because there is no active lookup table. This is an observable capability of the current design; whether it is intended for every locale or is too permissive for Russian remains a policy question, not a proven defect.

PiratesTextFormatter::GetStringTableName deliberately clears the table name for English US, so English US is the built-in source language. Russian maps to strings.tsv; GetLanguageCode returns enu for Russian so that overlay files keep the original GOG _ENU resource names.

The code declares the language IDs listed in §11.1, but the only full overlay directory in the checked main tree is localization/ru. The checked resources loose tree contains str_enc.str (428 bytes). All nine AssetManifests/Pak0..Pak8.json files were scanned: together they contain 15,105 entries and none lists a .str resource. Thus the checked package manifests do not provide evidence of an English-US STBL. This scan does not cover third-party or user-installed packages not represented by the pinned manifests.

The actual AssetIndex conflict-resolution order for every possible loose/archive combination was not exhaustively integration-tested during this revalidation.

### 17.3. Current runtime formatting and token expansion

The current-main source confirms the order:

ExpandTokens → Translate → ResolvePlaceholders → OnTextFormatted

The runtime path starts with SetText / AppendText and TextFormatter::FormatV. ExpandTokens processes the input before translation; Translate computes the key from the expanded string; ResolvePlaceholders substitutes captured call arguments into the translated template; postprocessing runs afterward.

Important current behaviors:

- Token names are matched case-insensitively. Variables are sorted by descending name length before lookup, so longer token names are considered before shorter prefixes.
- Unknown tokens retain their literal @ and remaining text.
- __VAR list values are inserted directly into the expanded lookup text before hashing. In the Russian locale these values come from the CP1251 text.ini overlay.
- __NUM value 1 is inserted literally as 1; other numbers are represented with numbered placeholders.
- __STR, __CHAR, and gender/name tokens are deferred through placeholders and resolved after lookup.
- OnTextFormatted performs additional byte-oriented postprocessing, including Canadian-English and special-day behavior.

This explains why the dynamic catalogue is a distinct lookup population: __VAR values are part of the pre-lookup string, so different localized values create different runtime hashes from the same source template.

ResolvePlaceholders reads the placeholder index as a single decimal digit and does not check it against the captured argument array bounds. The catalogue validator compares placeholder names/counts but does not prove that each numeric index is in range for every real call site. Indices 10 and above cannot be represented correctly by the current one-digit resolver, and an in-range digit that exceeds the actual captured argument count can access outside the array. This requires dedicated validation against call-site argument counts.

### 17.4. Hash algorithm and byte contract

The runtime Translate implementation computes a 32-bit rolling hash over the bytes of the expanded string:

hash = hash * 33 + *c

The authoring/validation tools implement the same recurrence after encoding the source using the row's explicit source_encoding (cp1252 by default, or cp1251 for dynamic strings containing localized token values). Bytes from 0x80 through 0xFF contribute as signed 8-bit values in the reference implementation.

The runtime loader reads the hash and translation columns. It does not recompute the hash from source or inspect source_encoding; those columns support validation/editing and documentation. Therefore a mismatch between authoring-time encoding and runtime bytes can silently orphan a translation.

For ASCII-only input, CP1251, CP1252 and UTF-8 bytes are identical. For non-ASCII input, the same visual text encoded in a different byte encoding produces a different hash. Moving the runtime lookup input from legacy CP1251/CP1252 bytes to UTF-8 would therefore break existing non-ASCII keys, including dynamic keys whose __VAR text is Russian.

The runtime expression uses plain C++ char; the signedness of plain char is implementation-defined. Current x86 builds are consistent with the checked Python signed-byte reference, and all current source-bearing keys match it, but the audit did not execute a cross-architecture comparison. The report's specific suggestion that AArch64 defaults to unsigned char was not independently established here and remains a portability hypothesis. Add a test on every supported ABI or make the signed-byte conversion explicit before treating this as a cross-platform invariant.

### 17.5. Exact current-main TSV inventory and source/hash checks

This integration re-read the exact Git blobs at c0a4d94 and independently parsed the quoted TSV records. The resulting counts reproduce the prior §11.3 inventory:

| File | Records | Unique keys | Non-empty source | Empty source | Empty translation | Duplicate keys |
|---|---:|---:|---:|---:|---:|---:|
| strings.tsv | 18,397 | 18,397 | 5,545 | 12,852 | 0 | 0 |
| strings-dynamic.tsv | 6,843 | 6,843 | 6,843 | 0 | 0 | 0 |
| catalogue.tsv | 662 | 662 resource/key pairs | 662 | 0 | 0 | 0 |

For source-bearing rows, the declared encoding distribution and exact hash verification are:

| File | source_encoding | Rows | Source/hash mismatches |
|---|---|---:|---:|
| strings.tsv | cp1251 | 5,211 | 0 |
| strings.tsv | cp1252 | 334 | 0 |
| strings-dynamic.tsv | cp1251 | 6,819 | 0 |
| strings-dynamic.tsv | cp1252 | 24 | 0 |

The hash check used the same signed-byte, 32-bit multiply-by-33 recurrence as the project Python reference functions. All 12,388 rows with source text reproduce the stored hash under their declared encoding. The static and dynamic hash sets have zero intersection, yielding 25,240 unique runtime hash keys in total.

catalogue.tsv contains 636 text.ini entries, 17 opening-sequence-one subtitle entries, and 9 opening-sequence-two subtitle entries. No duplicate (resource, key) pair or empty translation was found. The static strings.tsv also retains the previously noted nine source-equals-translation rows and one whitespace-only (not empty) translation.

The exact current-main blob IDs checked were:
- strings.tsv: 4e244cd41c1c9e1bf416dfed169af35a1ab6a932;
- strings-dynamic.tsv: a8f4d7614c3911345ad1b5747f432fc15ef0848c;
- catalogue.tsv: c5469a8672ff95a9cbbf8c51b2ddb6611f9890ff.

These checks validate the current table inventory and all rows that contain source text. They do not validate the semantic correctness of translations whose source is absent, prove that all hashes are used in game, or prove that every source text is current.

### 17.6. Source-less rows: provenance and recovery limits

The exporter tools/localization/export_string_catalog.py explicitly writes legacy STBL entries that are not present in the curated catalogue with:
- the existing 32-bit hash;
- source set to an empty string;
- the translation decoded from CP1251;
- source_encoding set to an empty string.

This confirms the mechanism that creates source-less imported rows. The Russian localization README also describes blank source fields as imported 1C entries that preserve only the original hash. The current exact count is 12,852.

The repository history was reported as a five-commit squashed chain beginning at f5c5e45; no pre-squash versions of the catalogue are available in the checked Git history. Therefore ordinary git log recovery of the missing source phrases is not a viable route.

No source phrase was restored or guessed in this pass. The source-code literal sweep, full resource-source sweep and lookup against a retail/1C English STBL were not performed. Potential sources remain:
- C++ string literals passed to SetText / AppendText; templates without tokens may be directly hashable, while token-bearing strings require reproducing ExpandTokens;
- the companion pirates-archlinux-rus repository's Assets/ALLFILES, mentioned by project documentation but not verified as an original English source;
- an English STBL from the same 1C/retail edition that generated the imported hashes.

The checked Pak0..Pak8 manifests contain no .str entries, and the 428-byte str_enc.str is the Canadian-English resource, not a complete English-US source catalogue. Until a candidate phrase reproduces an existing hash under the correct encoding and exact runtime expansion, it is not a recovered source.

The number of confirmed restorations in this pass is zero because no recovery sweep was run. This must not be interpreted as proof that no rows can be recovered. The main open risk is edition drift: the 1C source strings may differ in punctuation, spacing or wording from the GOG source embedded in this repository.

### 17.7. Catalogue loading behavior and corrections to the submitted report

The current StringTable code confirms:
- TSV static and dynamic catalogues are loaded into the same unordered_map.
- Any repeated hash across the two files returns STE_DUPLICATE_HASH, so the combined catalogue fails to open rather than applying a static/dynamic precedence rule.
- A missing strings-dynamic.tsv sidecar is ignored; an existing zero-length sidecar is a format error.
- Empty translation fields are accepted and stored. Lookup returns true for that key with an empty string; TextFormatter::Translate therefore does not take the missing-key fallback path. The displayed result can be empty. This behavior is tested, but whether it is intended should be decided explicitly.
- The runtime loader consumes the hash and translation fields; source/hash correctness is established by the Python-side validator, not by runtime loading.

One warning in the submitted report is not current: LoadDynamicCatalogue uses find_last_of with both slash and backslash separators. A full Windows-style path does not disable sidecar discovery for that reason. The current dynamic-catalogue harness also constructs paths with both separators and tests missing, empty, merged, duplicate, and non-strings.tsv cases.

The authoring tool tools/localization/build_overlay.py::decode_source does use heuristic decoding: UTF-8 BOM first, then an attempt at UTF-8, then CP1252 fallback. This is a build-time source-import heuristic, not runtime decoding. It should be replaced or constrained by explicit source-encoding metadata if the input set expands; the runtime output encoder writes CP1251 and normalizes selected characters for the existing bitmap fonts.

### 17.8. PR #79 and current test coverage

PR #79 (2652aafb86fd52621cdc445b8f03fa15b1489471) replaced StringTable's local UTF-8 decoder with the shared Utf8::DecodeNext, linked production Utf8.cpp into the catalogue harnesses, and documented the CP1251 runtime boundary. It did not change the hash recurrence, hash keys, source encodings, placeholder behavior, fallback, token expansion or CP1251 translation storage.

The tests currently present include:
- production-linked StringTable catalogue parsing and UTF-8/CP1251 conversion cases;
- real strings.tsv and strings-dynamic.tsv validation against the Python reference;
- static/dynamic duplicate-hash rejection;
- missing, empty, merged and non-applicable dynamic sidecar cases;
- exporter and validator tests;
- placeholder multiset checks for rows with source text.

The revalidation agent did not run tests because its environment was unavailable. The existing CI run #111 for exact baseline c0a4d94 was previously reported successful; that is prior CI evidence, not a new test execution for this audit.

Remaining test gaps include:
- actual runtime TextFormatter integration from token expansion through lookup and placeholder resolution;
- argument-index bounds and any use of more than ten arguments of one placeholder kind;
- explicit empty-translation policy;
- overlay-only locale with missing/invalid strings.tsv;
- char signedness and hash equality on every supported architecture;
- source-less row usage/recovery;
- full AssetIndex overlay conflict resolution and all actual SetText/AppendText call sites.

### 17.9. Consolidated status and remaining decisions

| Finding | Current status |
|---|---|
| Only localization/ru is a full overlay in the checked main tree | Confirmed current |
| English US uses built-in source text and no separate table name | Confirmed current |
| Russian overlay retains _ENU resource suffixes | Confirmed current |
| Overlay directory is mounted before the string table is opened | Confirmed current |
| Existing locale directory alone makes HasStringTable return true | Confirmed current; whether mixed mode is desirable is unresolved |
| Static and dynamic TSV counts are 18,397 and 6,843 | Recomputed and confirmed at c0a4d94 |
| 12,852 static rows have blank source | Recomputed and confirmed; exporter provenance is confirmed |
| All 12,388 source-bearing rows match their hashes under declared encodings | Recomputed; zero mismatches |
| Static/dynamic hash overlap | Recomputed; zero |
| No .str entry in pinned Pak0..Pak8 manifests | Confirmed by scanning all nine manifests |
| Exact original source phrase for every imported 1C row | Unresolved; recovery sweep not performed |
| Runtime hash is portable across architectures with different plain-char signedness | Unresolved; specific AArch64 concern remains a hypothesis |
| Empty translation should suppress fallback | Current behavior confirmed; policy unresolved |
| Build-time source encoding is always declared explicitly | Incorrect; decode_source uses heuristic fallback |
| LoadDynamicCatalogue fails on Windows backslash paths | Incorrect; both separators are handled |

The localization runtime/data revalidation is now complete to the extent described above. The broader recovery and integration work is not complete and should remain a separate task. Do not change the hash algorithm or rewrite the imported catalogue as part of UTF-8 migration.

### 17.10. Historical recommended next steps

> **Historical recommendations:** restored verbatim from the original audit text at the `c0a4d94` baseline. These were recommendations at the time of the localization audit, not a claim that all seven remain active tasks. The current work queue is §20.4; retain these recommendations as historical context and revisit an item only when its dependency is encountered.

1. Keep all existing runtime hashes and their legacy byte inputs stable. Preserve the current source encoding declarations and use explicit adapters at any future UTF-8 boundary.
2. Decide whether an empty translation intentionally means “display nothing”; add a test documenting the selected policy.
3. Decide whether a locale directory without a valid string table should be a valid overlay-only locale or should trigger a language fallback.
4. Add checked placeholder argument indexes using real SetText / AppendText call-site argument counts; do not rely only on placeholder-name multisets.
5. Perform a bounded source-recovery sweep: first parse C++ string literals and reproduce token expansion, then inspect candidate original STBL/package sources. Require exact hash equality before accepting any phrase.
6. Verify char signedness on every supported target or make the signed-byte behavior explicit in the runtime hash implementation.
7. Keep the build-time source-encoding policy explicit; do not silently broaden the current UTF-8/CP1252 heuristic.

These steps are recommendations. No localization implementation or data changes were performed by this audit.

## 18. Current-main revalidation: save serialization and binary compatibility

**Revalidation report received:** read-only source audit against main c0a4d94c4c967ed23c275f7974c677265fa2eb77. The resources submodule is pinned to 9670b872380232611887a65837e1841314b07fe7. The earlier serialization audit baseline is 448b6a9bbf8aca7a883a82b876ca8fd37a23c1d6.

The comparison from 448b6a9 to c0a4d94 contains two commits. The relevant production/test changes are the StringTable UTF-8 decoder reuse and its tests; SaveGame.cpp, FxText.cpp, FxWidgetBase.cpp and the audited Gamebryo stream implementation are unchanged. The source-level conclusions below were therefore rechecked against the current commit without a corresponding serializer rewrite.

**Scope and evidence:** this is a source revalidation, not a binary compatibility test. The auditor did not have a local checkout, game installation, original Windows/MSVC x86 toolchain or historical user files, and did not run tests. No project files, tests, resources, configuration, branches, commits or PRs were modified by the audit.

### 18.1. Serialization boundary map

The project uses multiple independent contracts:

| Format/subsystem | Current role | UTF-8 migration boundary |
|---|---|---|
| .pirates_savegame | Main game state and header | Preserve current core byte layout; add only versioned extension data |
| P64X | Length-prefixed extension chunks at the end of modern saves | Existing extensible location; Ironman patcher constrains chunk order |
| champ.ion | Hall-of-champions records and names | Preserve legacy reader; a separate new file/schema is safer |
| NIF/KF/KFM | Gamebryo scene/model/animation serialization | No generic skip-unknown-fields mechanism; class/schema versioning needed |
| FxText | Custom widget text/font data inside NIF object stream | Existing class has unsafe unvalidated lengths and no encoding marker |
| FPK | Runtime archive directory and opaque payloads | Resource names are byte-based encrypted/hash keys |
| .pse | Scrambled INI replacement, not a game save extension | Keep the current byte transform and INI contract legacy |
| STBL | Legacy binary string-table reader | Separate from save serialization; no UTF-8 writer in the audited subsystem |
| TSV catalogues | UTF-8 localization source/catalogue data | Separate loader converts translations to legacy CP1251 runtime bytes |
| FileStream | Raw byte I/O | Does not define encoding, endianness or field structure |

FileStream reads and writes byte counts; field encoding, numeric representation and record layout are chosen by its callers. .pse must not be conflated with .pirates_savegame: GetSaveFilePath creates .pirates_savegame for game saves, while IniFile uses a sibling .pse in place of its INI source.

### 18.2. Main .pirates_savegame layout and legacy contracts

The save header is:

1. 32-bit description byte length;
2. that many description bytes, without a trailing NUL;
3. player X and Y coordinates;
4. SAVE_FORMAT_MARKER = 100;
5. the ordered game-state core;
6. P64X extension for the modern build.

There is no general file magic or BOM in the main save header. The loader reads the marker where the difficulty field begins; a value other than 100 selects SV_LoadOld.

The core is not a self-describing field map. LoadOrSaveGameCore serializes fields in a fixed C++ call order, and LoadOrSaveData writes/reads raw memory. The same g_elapsedGameTicks value is serialized twice at different positions. This is a legacy layout detail; removing or moving either occurrence would shift all following fields.

The modern build preserves the old SavedCityStats record shape as a 32-byte structure (static_assert(sizeof(SavedCityStats) == 32)) and stores higher population values in P64X. Raw numeric and structure data also have no explicit endian marker; the current target ABIs are little-endian.

### 18.3. Name records and save descriptions

LoadOrSaveStrings serializes each NameRecord as:

int byteLength | byteLength raw text bytes | int gender | int plural

No NUL terminator, BOM or encoding ID is stored. The length comes from narrow String::Length() and therefore counts bytes. The function is used for city names and player ship names in the game core.

On read, the loader consumes the declared number of bytes, then assigns through the buffer's NUL-terminated pointer. If the payload contains an embedded NUL, the bytes after it are consumed from the file but not retained in the effective String. The current reader does not reject negative or unreasonably large lengths before asking the string buffer and stream to process them. It also sets the buffer length to the requested length after a short read. This is a malformed-file hardening issue, not permission to change the on-disk layout in the UTF-8 migration.

The save description is capped at 4095 bytes. It combines the player name, difficulty, location and date, with | delimiting the player name from the rest. The player name is recovered by tokenizing at the first |; this delimiter is not escaped. A UTF-8 description can be stored as bytes, but the current arbitrary 4095-byte truncation can split a multibyte sequence, and a literal | in a player name changes parsing. Any future Unicode description needs a policy for both truncation boundaries and delimiter escaping while preserving the old header for legacy files.

### 18.4. champ.ion legacy layout and error handling

The champion file stores a format word, newest-record index, count fixed 44-byte ChampionRecord entries, and then the names. CHAMPION_COUNT is 10.

The names loop calls LoadOrSaveStrings(names, count) inside a loop that itself runs count times. Consequently the serialized name section contains count * count name records: with the current count of ten, it is 100 sequential name records, i.e. ten repetitions of the ten-name array. Both load and save use this same layout today. Whether historical shipped/user champ.ion files confirm the full repeated structure has not been tested; do not simplify the loop without real-file fixtures.

LoadOrSaveChampions ignores the return values from the record and name reads/writes. LoadChampions returns true after a successful file open even if the internal read was incomplete; save-side write/close results are likewise not propagated as a comprehensive success result. Preserve the legacy parser as-is for compatibility analysis, and harden it separately with explicit malformed-file tests.

### 18.5. Ironman save-name field

g_ironManSaveName is a 64-byte fixed array stored as raw bytes in P64X. A previous blanket warning that its current NUL termination may split UTF-8 is too broad.

The current StartIronManCareer generator copies at most 24 bytes of the captain's name but retains only ASCII [A-Za-z0-9]; every other input byte becomes _. It then appends the fixed prefix and eight hexadecimal digits. Thus the current generated filename is ASCII, not UTF-8 user-visible text. LoadOrSaveExtension forces the last array byte to NUL on load. This is safe for the current ASCII generator; if the generator is ever widened, filename encoding and truncation must be redesigned explicitly.

### 18.6. P64X extension and Ironman fight patching

P64X is a magic followed by (uint32 tag, uint32 payloadSize, payload bytes) chunks and an END tag (tag == 0, size written as zero). The current tags are:

| Tag | Payload | Current size/format |
|---:|---|---|
| 1 | Additional city population levels | unsigned short[CITY_COUNT] |
| 2 | Ironman save name | 64 raw bytes |
| 3 | Ironman fight state | 13 native int fields, 52 bytes on current targets |
| 0 | END | zero-byte payload |

The reader processes known chunks when their size matches the expected size and skips other chunks by their declared size. This gives P64X a usable extension point for a new explicitly versioned UTF-8 payload. Unknown chunks can be skipped, but the parser is not a robust damaged-file validator: it does not first prove that declared sizes fit in the remaining file, treats short reads while skipping as a graceful end of the extension, does not validate END size, and ignores bytes after END. Known tags with unexpected sizes are skipped as unknown.

PatchIronManFightInSave does not search for tag 3. It seeks to EOF - (sizeof(IronManFight) + 8) and overwrites the presumed final fight payload. Current Ironman chunk order is tag 2 (name), tag 3 (fight), then the eight-byte END header. IronManFight is 13 ints (52 bytes), so the last 60 bytes are exactly fight payload plus END header.

This is an active runtime dependency: IronManScene::Started and non-full IronManScene::Result call the patcher; the Ironman fight guard also creates/saves the career during the fight lifecycle.

Therefore a new P64X UTF-8 chunk may be inserted before the fight chunk without invalidating the current positional patch, but must not be appended after it while that patch remains unchanged. A safer future hardening design would locate the tag and validate bounds or retain the payload offset from serialization. Any such redesign needs its own golden P64X/Ironman fixtures.

The current code comment says the original game ignores extension data after its known save fields. This is an architectural compatibility claim in source comments, not a completed oracle test proving that an original executable loads a modern P64X file. The old-loader compatibility requirement must remain explicitly unverified until tested with the original game.

### 18.7. NiBinaryStream / NiStream and NIF compatibility

The active NiBinaryLoadSave.h implementation is the native-memory path: scalar/array loads use Read(pValue, sizeof(T) * count) and saves use Write(pValue, sizeof(T) * count). Enum helpers use a native int-sized value. There is no byte swapping or explicit little-endian conversion in this layer.

The current Windows x86 and Linux x86-64 builds agree because both are little-endian. This is not a cross-endian file-format guarantee; a big-endian target would not automatically read/write equivalent NIF numeric fields.

NiStream writes a text header, then binary version/user-version/object-count fields and the object graph. The loader accepts only its compiled NIF version range and configured user-version range. On modern NIF versions it reads an RTTI table and object groups before object bodies; older formats read the RTTI name inline before the object body.

SaveCString stores a 32-bit length followed by raw bytes, without NUL or encoding metadata. LoadCString reads the length, allocates length plus one, reads the bytes and appends NUL. These strings are used for both textual content and internal object/resource identifiers; their individual encodings cannot be inferred merely from the helper.

The stream does not wrap each object body in a general length-delimited block. An unknown RTTI class fails object creation/loading, and appending fields to a known class without a corresponding version-aware reader shifts the following stream position. There is no generic mechanism to skip unknown fields inside existing NIF object classes. A UTF-8 migration must therefore classify each field and version any class serialization that actually changes; do not globally convert every NiStream CString.

LoadRTTIString reads a declared length into a 256-byte stack buffer but only protects the bounds with assert. In a release build, malformed length data is not safely rejected by that assertion alone.

### 18.8. FxText and FxWidget binary contracts

FxText::SaveBinary writes the base widget, float version 1.0, font-path length and raw font-path bytes, text length and raw text bytes, then flags. Neither string carries an encoding ID or NUL terminator. FxText::LoadBinary reads the version but does not validate it.

The font path is read into char fontPath[512] without checking the incoming length. Length 511 fits with the appended NUL; length 512 already places the NUL out of bounds, and larger/negative lengths also produce unsafe reads/writes. Text length is also trusted and the actual read count is not validated before the buffer is released at the requested length.

FxWidget stores 20 sequence integers and a fixed 256-byte KFM path. The path is written as the filename only, without the directory. The loader reads all 256 bytes without guaranteeing a trailing NUL; constructors also copy the incoming path with unbounded strcpy. These are existing serialization safety constraints, not UTF-8 features.

The audit did not establish which shipped NIF files contain serialized FxText instances. A full RTTI scan over real resource files is still required before determining how many shipped assets are affected by a change to this custom class.

### 18.9. FPK resource names, CRC, .pse, and filesystem paths

FPK directory fields are read into native integers by the runtime. The Python extractor documents the byte layout as little-endian: version/count, per-entry name length, name bytes encoded by adding one to each byte, alignment padding, file time, payload size and absolute offset. The runtime supports archive versions up to its configured maximum, but its count/name-length checks are weaker than the Python extractor's defensive validation.

The runtime decrypts each archived name with the existing byte-wise -1 transform and computes CRC over those bytes. Ordinary loose-file lookup normalizes separators and ASCII case before computing the same byte-oriented resource hash, while the FPK archive-name path hashes the decrypted name directly. Existing tests explicitly characterize ASCII case folding and demonstrate that Russian CP1251 upper/lower-case names are not folded equivalently by the lookup route.

These names are resource identifiers, not display text. Changing their bytes to UTF-8 would alter lookup hashes and break existing FPK resources. Preserve the encryption transform, raw bytes and CRC behavior. A future Unicode display path should be separate metadata keyed by a stable existing ASCII/legacy resource identifier.

The .pse file is a sibling replacement for an INI, not a game save. IniFile::Load checks for the .pse, reads it line by line, applies String::Decrypt and parses the resulting temporary text; IniFile::Save(..., encrypt=true) writes it. String::Encrypt/Decrypt are reversible per-byte increment/decrement operations with a special 0xFF ↔ 0x01 wrap. This is obfuscation/byte transformation, not cryptographic encryption or charset conversion. No format version, BOM or encoding marker is stored; retain existing .pse files as a legacy boundary.

FileStream::Open uses CreateFileA; OpenWide converts a wide path through %S into a narrow MAX_PATH buffer. UTF-8 content and Unicode filesystem-path support are separate tasks. UTF-8 bytes in a file do not make the current path APIs UTF-8-aware.

### 18.10. Other formats and test coverage

STBL is a separate binary string-table format, not a savegame. The active subsystem reads it but has no corresponding writer in the audited path. The pinned resources tree reportedly has no .stbl assets. Do not treat the TSV UTF-8 catalogue loader as a migration of legacy STBL entries.

The audited tests provide useful but incomplete coverage:
- tests/logic/save.cpp exercises a save oracle: it compares a save produced by the project with the original game's save and loads an original save into the project build. It requires the Windows/MSVC x86 oracle environment and original assets. It does not cover P64X unknown chunks, Ironman patching, or champ.ion.
- tests/test_unfpk.py and tests/test_unfpk_hardening.py cover the Python FPK extractor; they do not prove the C++ runtime archive reader has identical hardening.
- tests/test_asset_name_hash.py characterizes CRC and byte-based identifier lookup, including lack of Russian case folding.
- tests/test_string_class.py covers the legacy string transform, not every .pse file/INI integration.
- tests/test_string_catalogue_runtime.py covers STBL/TSV catalogue code and its CP1251 adapter, not general save/NIF serialization.
- tests/engine/nifload.py exercises NIF/KF/KFM loading, but does not prove a new writer remains readable by the old loader.

No tests were executed by this audit. In particular, the following compatibility evidence remains absent:
1. A golden fixture for an actual historical .pirates_savegame and its P64X extension.
2. Loading a new P64X save with the original game executable.
3. Historical champ.ion fixtures confirming the repeated name-array layout.
4. A complete RTTI inventory of shipped NIF/KF/KFM resources and confirmation of real FxText use.
5. Windows/Linux byte-identical serialization tests and cross-endian policy.
6. Malformed-file tests for negative/oversized lengths, truncated reads, invalid P64X sizes, and bad KFM/font paths.

### 18.11. UTF-8 migration constraints and remaining decisions

The source-level audit supports this conservative plan:

1. Keep all existing SaveGame core bytes, field order, NameRecord legacy encoding, champ.ion, NIF class layouts, FPK identifiers/CRC, and .pse transformations unchanged.
2. If UTF-8 user-visible names must be persisted in modern saves, add an explicitly tagged/versioned P64X payload with encoding ID, schema version, field IDs and byte lengths. The new reader can use it when valid and fall back to existing legacy fields when it is absent.
3. Keep the new P64X text chunk before tag 3 (Ironman fight) until the positional patcher is replaced with a tag-aware, bounds-checked implementation.
4. Provide a legacy representation alongside the new UTF-8 payload where old-build loadability is a requirement. Verify this with the original executable, not only source comments.
5. Treat champ.ion separately. Preserve its current reader and repeated-array legacy layout; use a different versioned file for a Unicode champion table rather than rewriting the old file in place.
6. For NIF, do not append UTF-8 fields to existing classes blindly. First inventory real RTTI use, then choose versioned class serialization or external sidecar metadata keyed by stable legacy IDs.
7. Keep resource identifiers and paths distinct from user-visible text. Do not change FPK name encoding, CRC, or existing .pse bytes as part of this migration.
8. Add bounds/short-read hardening as separate changes with malformed-file fixtures. Avoid folding incidental serializer repairs into the first UTF-8 consumer migration.

Open design questions:
- Is continued loadability by the original game a strict requirement for modern saves, or is importing old saves sufficient for the new version?
- Should UTF-8 names be stored only in P64X while legacy fields keep a representable fallback?
- Should champ.ion move to a separate new file, and how long must the legacy table remain readable?
- Do any shipped NIF assets actually contain FxText text/path data that the game saves back out?
- What is the supported target architecture/endian contract for future binary writing?
- Which length limits and malformed-file policies should be hardened without invalidating legitimate historical files?

The serialization source revalidation is complete for the code paths listed above. External/original-executable compatibility, real historical champ.ion evidence and shipped NIF/FxText reachability remain open. No production implementation or test changes were made by this audit.

### 19. Consolidated P64X UTF-8 names specification

This section records the selected save-serialization design. The codec and Modern runtime integration were subsequently implemented by PRs #84 and #86. Original-executable compatibility remains unverified; see §20.

#### 19.1. Decision and scope

Use the existing P64X extension and add tag 4, `SAVE_CHUNK_UTF8_NAMES`, for the full UTF-8 forms of the serialized user-visible names:

| Field ID | Name | Indexes | Required records |
|---:|---|---:|---:|
| 1 | Player name | 0 | 1 |
| 2 | City names | 0..127 | 128 |
| 3 | Player ship names | 0..7 | 8 |
| | **Total** | | **137** |

The player name is currently stored in the save description, not in `LoadOrSaveStrings`. City and player-ship names are stored in the legacy core through `LoadOrSaveStrings`. The latter continues to store each record's `gender` and `plural`; the new chunk stores only the full text. The technical Ironman filename in tag 2 is not a user-visible name and is out of scope.

The new chunk is optional. Its absence, including in all historical saves, means that the reader uses the existing legacy fields. Existing legacy core bytes, field order, SAVE_FORMAT_MARKER, and tags 1–3 remain unchanged.

#### 19.2. Payload schema v1

The outer P64X envelope remains the existing sequence of 32-bit tag, 32-bit payload size, and payload bytes. Its existing representation is not changed. The new payload's numeric fields are explicitly little-endian and must not be written by dumping a C++ structure, so its representation does not depend on compiler padding or ABI.

Payload layout:

```text
u16 schema_version = 1
u16 encoding_id    = 1       // strict UTF-8
u32 record_count   = 137

Entry[record_count], in deterministic order:
    u16 field_id
    u16 flags         = 0
    u32 index
    u32 byte_length
    byte[byte_length] utf8_text

u32 crc32
```

The CRC is the final field, not part of its own input. Calculate CRC-32/ISO-HDLC over every payload byte from `schema_version` through the final byte of the final entry, excluding the trailing CRC field. Parameters: reflected polynomial `0xEDB88320` (normal representation `0x04C11DB7`), initial value `0xFFFFFFFF`, final XOR `0xFFFFFFFF`. The implementation must include a known-vector test: ASCII `123456789` produces `0xCBF43926`.

Entries are serialized in this order: player name at index 0; city names 0 through 127; player ship names 0 through 7. Empty strings are represented by a present entry with byte length zero.

#### 19.3. Limits and validation contract

Schema v1 uses these fixed limits:

| Property | Limit |
|---|---:|
| Maximum UTF-8 byte length of one name | 1024 |
| Maximum tag 4 payload size | 256 KiB |
| Record count | Exactly 137 |
| Number of recognized fields | Exactly the three field IDs above |

At the maximum per-name length, the payload occupies 141,944 bytes: 8-byte payload header, 137 records of 12-byte entry header plus 1,024 bytes, and a 4-byte CRC. This fits within the 256 KiB chunk limit.

The 1,024-byte limit is a schema-v1 storage bound, not a claim about the existing input widgets. In particular, the current 25-element name editor limit is byte-oriented and must not be treated as a Unicode code-point limit or copied into the UTF-8 format contract. The 4,096-byte alternative from one report is not selected for v1; there is no demonstrated need for it, and 1,024 bytes already provides substantial space for game names.

Validation rules:

- `encoding_id = 1` means strict UTF-8; no BOM and no encoding autodetection.
- Reject invalid UTF-8, overlong encodings, surrogate code points, values above U+10FFFF, and embedded NUL bytes.
- Do not normalize Unicode. Preserve the exact validated UTF-8 bytes.
- `flags` must be zero.
- The record count must equal 137.
- Each known field must have exactly the allowed index set and appear exactly once.
- Reject duplicate `(field_id, index)` pairs, out-of-range indexes, missing entries, unknown field IDs, unexpected flags, invalid lengths, bad CRC, unknown schema versions, and unknown encoding IDs.
- Any invalidity rejects the entire tag 4. Schema v1 does not skip unknown field IDs; future fields require a new schema version.

Rejecting the complete v1 chunk rather than trying to preserve a subset keeps the format small and deterministic. It also avoids silently mixing a partially restored Unicode name set with legacy values.

#### 19.4. Legacy fallback and original-game compatibility

New saves retain the existing legacy representation and add the full names in tag 4. The legacy fields are a fallback for older readers; tag 4 is authoritative for the new implementation once runtime support is ready.

Legacy fallback conversion must be a dedicated, explicitly lossy operation. It must not reuse a generic CP1251 conversion helper without verifying that helper's normalization and replacement semantics. The fallback policy is:

- Encode characters exactly representable in the legacy code page used by the target game build.
- Replace unrepresentable characters with ASCII `?`.
- Apply any legacy-only `Ё/ё` mapping explicitly; never change the UTF-8 payload.
- Replace `|` in the legacy player-name description with a safe character such as `-`, because the existing header parser uses the first `|` as a delimiter.
- Preserve existing description length and legacy field layout rules. Never truncate the authoritative UTF-8 payload to fit a legacy field.

The current save-menu header-only path closes the file after reading the description and coordinates. It does not reach P64X. Therefore the save-list preview will display the legacy player-name fallback; the full UTF-8 name becomes available only after a full load. This is accepted for the first iteration.

The source comment in `SaveGame.cpp` says the original executable ignores trailing extension data and drops it when it saves. This is not experimental proof. Original-executable compatibility remains **unverified** until a real load/save round trip is run. This uncertainty is not a reason to block implementation of the optional extension with a retained legacy representation; it must simply not be advertised as empirically confirmed. If the original game re-saves a modern save, it may discard tag 4 and therefore the full UTF-8 names.

#### 19.5. Runtime ownership before the full UTF-8 migration

A valid UTF-8 payload must not be copied directly into the current `NameRecord.text` fields and then treated as generally safe. `String` and several consumers remain byte-oriented; editing, measurement, formatting, wrapping, rendering, and other string operations have not all completed their UTF-8 migration.

Until those consumers are ready, the full names must live in a persistent, explicit UTF-8 name store separate from the legacy `String` objects. The new save writer reads the authoritative full names from that store; the loader populates it only after the complete tag and extension validate. Legacy `NameRecord.text` values remain available to the existing runtime as fallback. Any edit to one of these names must update the UTF-8 store or explicitly invalidate/replace the corresponding authoritative entry, so a later save cannot silently revert to stale data.

This is a required architectural boundary for the first implementation. Applying UTF-8 names to the existing game strings is a later consumer/runtime migration step, not part of the P64X parser itself.

#### 19.6. P64X ordering and old-reader behavior

The Ironman fight patcher still writes at `EOF - (sizeof(IronManFight) + 8)`; it expects the fight payload to be immediately followed by the eight-byte END header. Do not change that patcher as part of the first UTF-8 save implementation.

Required order:

Regular save:

```text
P64X magic
tag 1: CITY_POPULATION
tag 4: UTF8_NAMES
tag 0: END (size 0)
```

Ironman save:

```text
P64X magic
tag 1: CITY_POPULATION
tag 2: IRON_MAN
tag 4: UTF8_NAMES
tag 3: IRON_MAN_FIGHT
tag 0: END (size 0)
```

Tag 4 must always precede tag 3. This preserves the current fight-patcher offset. The existing reader's unknown-chunk path also gives the preceding Modern reader a way to skip tag 4 and continue to tag 3; this is supported by source structure but still needs a regression test. Keep fight last even if a future tag-aware patcher is introduced, for compatibility with builds that still use the positional patcher.

#### 19.7. Atomic load and damaged-extension behavior

Read tag 4 into bounded temporary storage. Check its declared size against both the 256 KiB limit and the remaining file length before allocating or reading. Validate the entire payload, including CRC and all 137 entries, before making any UTF-8 names visible to the persistent UTF-8 store.

Apply the prepared set only after the complete P64X extension reaches a structurally valid END. If tag 4 is duplicated, malformed, truncated, or followed by a structurally damaged extension, apply none of its names and retain the legacy values. A damaged optional extension should not by itself make an otherwise readable legacy core unusable; report/diagnose the ignored extension.

Unknown outer P64X tags continue to be skipped by their declared sizes only after bounds checks. Validate END size as zero for the new parser path. Hardening of unrelated legacy core lengths remains a separate task and must not be folded into this feature.

#### 19.8. Implemented sequence and test record

The schema codec and Modern P64X runtime integration were subsequently implemented in PRs #84 and #86. The sequence below is retained as the historical implementation plan; it is not an outstanding task list.

The delivered implementation follows this bounded sequence:

1. Add schema-v1 encode/decode helpers and unit tests, independent of `NameRecord`.
2. Add the persistent UTF-8 name set and explicit synchronization points for name edits.
3. Integrate tag 4 with the P64X writer and reader, preserving all legacy core fields and tags 1–3.
4. Add ordinary and Ironman fixtures; verify tag 4 precedes tag 3 and the existing fight patch offset remains valid.
5. Test legacy saves without P64X, old P64X saves without tag 4, valid UTF-8 round trips, and malformed/duplicate/truncated tag 4 fallback behavior.
6. Test the previous Modern reader's ability to skip tag 4 and still load the following Ironman fight chunk.
7. Keep original-executable load/save as a separate compatibility experiment. Record it when the executable environment is available; do not describe the result as confirmed before then.

PR #84 added the standalone codec and compiler-backed validation. PR #86 added production-backed P64X extension/store integration tests and exercised valid, malformed, missing-tag and fleet-reconciliation cases. These tests do not establish original-executable load/save compatibility; that remains a separate external oracle experiment.

#### 19.9. Consolidated conclusion

The selected direction is an optional P64X tag 4 with schema v1, encoding ID 1, exactly 137 indexed entries, 1,024-byte per-name limit, 256 KiB payload limit, strict UTF-8 validation, and trailing CRC-32/ISO-HDLC. Preserve the legacy core and fallback names. Place tag 4 before the Ironman fight chunk. Keep authoritative UTF-8 names outside the current byte-oriented `String` runtime until its consumers are migrated.

The schema helpers, persistent UTF-8 name store, P64X tag-4 integration, and regression tests have been implemented in PRs #84 and #86. The remaining unknown about original-executable acceptance is an external compatibility result; do not describe it as verified until an actual original-executable load/save experiment succeeds.

## 20. Current UTF-8 migration status and next work packages

**Status date:** 2026-12-25  
**Source-code baseline:** `14cb0ec4ca67b29aedf144363e4bfd2f66979f34`  
**Purpose:** this section supersedes stale “next step” recommendations in earlier planning snapshots. It separates available APIs from consumers actually migrated to them.

### 20.1. Implementation ledger

| Area | Merged work / open PR | Current result |
|---|---|---|
| UTF-8 primitives and explicit text value | PRs #77, #78, #87 | Strict UTF-8 scalar decoding/validation, explicit CP1251 compatibility helpers, and owning Utf8Text / code-point editor APIs exist. They coexist with legacy strings; they do not redefine them. |
| Formatting and output safety | PR #90 | String::FormatV, the Linux Microsoft-printf shim, bounded TextFormatter copies, and fixed game text-buffer copies have hardened sizing/bounds. Legacy unbounded sprintf / vsprintf entry points still depend on caller-provided capacity. |
| Unicode font format and rendering | PRs #89, #92 | Modern Unicode font descriptors and code-point paths for glyph lookup, measurement, geometry, wrapping, and truncation exist. Legacy .fnt loading remains supported. The presence of the new path does not mean every screen or asset has switched to it. |
| Russian font coverage | PR #97 | The five active Russian bitmap-font pairs contain dedicated Ё/ё glyph slots; localization generation preserves those letters. This extends the legacy Russian glyph repertoire but is not universal Unicode atlas coverage. |
| Text input and editing | PR #94 | Modern SDL/Linux player and ship name entry has a UTF-8 editor with scalar-indexed cursor/editing and committed-text queue handling. Input remains constrained by the active legacy name-font/code-page bridge; unsupported characters are rejected. Windows retains its pre-existing byte-oriented name-entry path and has not received equivalent native UTF-16/IME migration. The repository does not maintain a macOS port; shared `PIRATES_MACOS` guards are not evidence of a supported macOS build. |
| Save-game persistence | PRs #84, #86 | Modern saves use the optional P64X tag 4 UTF-8 names payload (schema v1) for player, city, and player-ship names. The authoritative UTF-8 store is separate from legacy String fields; legacy core bytes and old-format fallback remain. Original-executable load/save interoperability is not experimentally verified. |
| Explicit UTF-8 file import | PRs #95, #96, #99 | A strict UTF-8 asset reader exists. Opening subtitles, Pirateopedia and Russian credits have dedicated Modern UTF-8 paths. Credits additionally have a generated strict CP1251 companion selected for matching builds. These changes are resource-family-specific, not a general TextFileStream migration. |
| Localization catalogue lookup | PR #100 | StringTable::LookupUtf8 provides lossless access to validated static/dynamic TSV translations while retaining the legacy CP1251 lookup. |
| UTF-8 formatting and consumer migration | PRs #101, #104, #115, #119, #117, #121, #123 and #124 | The typed tokenized formatter and shared bounded buffer adapters are available; the lossless NameRecord bridge preserves gender/plural metadata. Formatter Package 1 is complete (146 active migrations); Package 2 is complete (209 active migrations across seven files). Legacy formatter calls remain as compatibility fallbacks; Package 3 is inventoried but not implemented. |
| Russian name-table import | PR #111 (merged; main `f5ee0c5a`) | Modern Russian loads four explicit `*_UTF8_ENU.txt` resources, validates full tables transactionally, converts strictly at the `NameRecord::text` compatibility boundary, and retries the preserved CP1251 resource on failure. Other locales retain their declared existing routes. This is a resource/import migration, not yet UTF-8 in-memory storage for every name table. |
| P64X save failure propagation | PR #109 (merged; merge commit `6915e39e`) | Modern save preparation validates/reconciles the UTF-8 name set before opening the destination for writing; failure refuses the save instead of silently omitting tag 4. P64X schema and legacy core bytes are unchanged. |

### 20.2. Current API versus migrated runtime consumers

**Available Modern APIs**
- Utf8 and Utf8Text provide strict scalar-oriented primitives and an owning validated UTF-8 value.
- Utf8TextEditor provides code-point-indexed editing, but does not implement grapheme-cluster navigation.
- ReadUtf8TextAsset reads through AssetStream, validates the complete UTF-8 payload, and preserves the existing loose-file/archive and overlay lookup order.
- StringTable::LookupUtf8 exposes exact validated translation bytes.
- TextFormatter::FormatUtf8Literal provides the separate literal-only path; `TextFormatter::FormatUtf8` adds typed token expansion, placeholder translation/reordering, and UTF-8 arguments.
- Modern font/layout code can process UTF-8 text through Unicode-aware glyph and layout paths.
- P64X tag 4 can persist the full UTF-8 name set separately from legacy name fields.

**Consumers migrated in merged PRs**
- Opening-movie subtitles: only the two opening subtitle paths are UTF-8-first.
- Pirateopedia: article text, titles, link targets, collation, alphabet lookup and truncation have a Modern UTF-8 path.
- Russian credits: Modern UTF-8 resource loading, with a matching-build CP1251 companion.
- Russian name tables: Modern uses four explicit UTF-8 name-list resources for cities, locations, ships and pirates; validates and stages each complete table, then strictly converts into the existing byte-oriented `NameRecord::text`. Original CP1251 files remain the fallback. Other locales are not migrated by PR #111.
- New-game player and ship name entry on SDL platforms: UTF-8 editor and P64X name-store synchronization.
- Formatter Package 1 consumers are migrated in PRs #115 and #119: 146 active operations across nine files, with 13 specified legacy/frozen candidates retained.
- Formatter Package 2 consumers are migrated in PRs #123 and #124: 209 active operations across seven files. The migration uses the lossless NameRecord bridge from PR #117 and shared append-buffer adapter from PR #121. Three source operations remain intentionally excluded; additional checked UTF-8 separator/space/newline appends protect complete output chains.
- Formatter Package 3 has a read-only source inventory in docs/formatter-package-3-inventory.md (PR #122): 325 formatter operations (200 SetText, 125 AppendText) across seven src/town/ files. Its implementation has not started.
- Font/layout UTF-8 support is implemented, but existing screen/font-resource adoption is not complete.

### 20.3. Remaining compatibility bridges and limitations

1. **Legacy strings remain legacy.** String is byte-oriented and WideString is a sequence of UTF-16 code units. No global reinterpretation or implicit UTF-8 conversion has occurred.
2. **Legacy formatter entry points remain byte-oriented.** Existing `SetText`, `AppendText`, `FormatV`, `ExpandTokens`, `Translate`, and `ResolvePlaceholders` remain on the legacy `String` path. The additive Modern-only `TextFormatter::FormatUtf8` API supports typed UTF-8 token arguments and placeholder translation without changing those legacy entry points. `FormatUtf8Literal` remains the separate literal-only API.
3. **TextFileStream remains a legacy byte/wide reader, not a general UTF-8 decoder.** PR #107 hardens the `PIRATES_BUGFIX` Modern path against short reads, failed probes, odd UTF-16 payloads and unsupported UTF-32 / UTF-16 BE, while preserving the matching/original detector path. It does not turn ordinary narrow `String` data into typed UTF-8; `ReadUtf8TextAsset` remains a separate strict import API.
4. **Name-table migration is explicit but bounded.** For Modern Russian, PR #111 adds four UTF-8 resources (`CityNames_UTF8_ENU.txt`, `Location_Names_UTF8_ENU.txt`, `ShipNames_UTF8_ENU.txt`, `PirateNames_UTF8_ENU.txt`). The loader validates a complete table before publication and converts strictly into the existing byte-oriented `NameRecord::text` compatibility representation; on failure it retries the distinct original CP1251 resource. The CP1251 resources remain intact, and other languages keep their existing reader paths. The P64X UTF-8 store remains narrower: player name, city names and player-ship names only. Therefore this is not yet typed UTF-8 storage for all name-table entries or consumers.
5. **The `.ufnt` font path is not wired into the game yet.** The font audit found no `.ufnt` request in `src/` and no `.ufnt` descriptor or Unicode atlas in the full resources tree at pinned commit `9670b872380232611887a65837e1841314b07fe7`. Current screens request legacy `.fnt` fonts; PR #92 already provides UTF-8 code-point rendering through the legacy-font compatibility path. The five Russian overlays have 188 glyph records with verified Ё/ё artwork; base fonts have 186. This is still limited repertoire, not arbitrary-Unicode coverage. The audit proposes a descriptor-only `.ufnt` pilot for subtitles using existing atlas pixels, but that would validate font selection/loading rather than add glyph coverage. Analyst 4's later report states that a complete player-visible resource scan was performed and concludes that the current Russian/English repertoire is covered. The submitted report does not include the raw frequency table or a standalone scan artifact, so the result is recorded as an analyst finding rather than an independently reproduced repository check; see §21.2 and `docs/unicode-font-audit.md`.
6. **Input platform coverage differs.** The new editor is integrated into the SDL/Linux path. Windows input/IME remains on the pre-existing legacy path. The repository does not maintain a macOS port. The SDL editor is code-point-aware, not a full grapheme-cluster editor; the gamepad name grid remains ASCII-oriented.
7. **Persistence compatibility has an explicit unknown.** Old saves fall back to legacy fields and modern saves add tag 4. The original game executable's behavior when loading/resaving a tag-4 save has not been experimentally established.
8. **Keep resource encoding boundaries explicit.** Credits has a dedicated CP1251 companion for its existing legacy byte path. The matching build is a function-comparison oracle, not a runnable game; do not describe it as a supported runtime or impose a blanket runtime-resource requirement on it. Where a matching/oracle comparison requires historic bytes, preserve its existing resource and code-path contract. For the Modern build, select UTF-8 explicitly and convert only at a documented legacy consumer boundary.
9. **Windows behavior is historical and out of scope.** Linux/Arch is the only supported project target. Do not add Windows compiler/runtime checks, ACP/CRT work, native input, IME, or Windows-specific serialization requirements.

### 20.4. Active work packages

All engineering work starts from the current `main` (at this audit update: `a05d63a941c7492c67ca2f8c78060ab9ae71b803`) or a later main commit. Agents must rebase/reconcile against the current main before opening a PR; the listed SHA is the minimum common baseline, not a requirement to branch from an outdated snapshot. These packages are intentionally bounded and must not change global `String` / `WideString` semantics.

#### Package A — Typed UTF-8 tokenized TextFormatter (implemented in PR #104)

**Status:** Merged into `main` by PR #104 (merge commit `971694da770040ba4be25d2112b314470dec1553`). This work package is complete and must not be assigned again.

- Added a separate typed Modern-only argument API; no C variadic arguments are used.
- Supports all existing token kinds, UTF-8 string/character arguments, name gender/plural metadata, numbered placeholders and translation argument reordering.
- Preserves the existing placeholder contract and uses `StringTable::LookupUtf8`. After token expansion, the catalogue lookup key is built from expanded source bytes in the configured legacy code page (`PIRATES_LEGACY_CODEPAGE`, CP1251 or CP1252), then hashed with the existing signed-byte `hash = hash * 33 + byte` recurrence; the UTF-8 display expansion is not hashed. Legacy `__VAR` list values contribute their original bytes. A BOM-marked UTF-8 list value is validated as UTF-8 and explicitly encoded to the configured legacy code page for the key. If any source scalar is not representable, lookup is skipped and the expanded UTF-8 fallback is returned.
- Rejects malformed source/translation text, invalid syntax, missing or mismatched arguments, and malformed placeholders atomically.
- Leaves every legacy formatter entry point and implementation unchanged.
- Dependencies were merged in PRs #100 and #101.

#### Package B — TextFileStream safety (implemented in PR #107)

**Status:** Merged into `main` by PR #107 (merge commit `127238952d6906f9800ae90d0e76251304fdc0f0`). This work package is complete and must not be assigned again.

- The Modern `PIRATES_BUGFIX` path retries positive short reads, rejects zero-progress/impossible reads and failed probes, and stages loaded text before publishing it.
- Odd-length UTF-16 payloads, UTF-32 BOMs and UTF-16 BE are rejected explicitly; failed loads invalidate representations, close the stream and return `FR_OpenFailed`.
- Modern UTF-8-BOM metadata is cleared before probing and set only when a UTF-8 BOM is recognized.
- Matching/original detector and loader behavior remains on its original branch.
- Production-linked stream and detector tests cover short reads, truncation, BOM policy, and Modern metadata.

#### Package C — Explicit UTF-8 name-table import with a strict legacy boundary (implemented in PR #111)

**Status:** Complete. PR #111 was squash-merged into `main` at `f5ee0c5a000a922c2d6a4d9f387b8c30fa2cca3d`. The four Modern Russian UTF-8 resources, strict configured-code-page boundary, transactional table validation/publication, CP1251 fallback and startup failure propagation are implemented. Do not reassign Package C. The original specification below is retained as the implementation contract and historical rationale.

**Scope decision:** this package migrates the Modern resource-import boundary, not the in-memory representation of every name table. `NameRecord::text` remains a byte-oriented `String` consumed by existing legacy formatting, gameplay and rendering code. Do not copy UTF-8 bytes directly into it, and do not introduce a parallel UTF-8 store for all table entries in this package.

**Language selection is separate from encoding selection.** `NameTables.cpp` constructs each path with `g_textFormatter.GetLanguageCode()`. The global object is a `PiratesTextFormatter`, whose override prepends `_` and uppercases the base language code (for example, `_NLD`); it also maps English Canada to `_ENU`. Russian's base code is also `enu`, so its locale overlay deliberately shares the English-US suffix. The table below lists the final runtime suffix and filename, not the intermediate code returned by `TextFormatter`.

| Language | ID | Final `PiratesTextFormatter::GetLanguageCode()` suffix | Name-list files / declared format | Modern reader for this package |
|---|---:|---|---|---|
| English US + English Canada | 6 / 9 | `_ENU` for both | Same four runtime name-list paths: `CityNames_ENU.txt`, `ShipNames_ENU.txt`, `Location_Names_ENU.txt`, `PirateNames_ENU.txt`; their pinned source assets under `Assets/lang0/` are UTF-16 LE with BOM (`FF FE`). Canada is a gameplay/speech variant, not a separate name-list resource set. | Preserve the existing `TextFileStream` + `ReadNameLine` wide-mode route unchanged for both languages; do not call `ReadUtf8TextAsset` or add an English UTF-8 branch in Package C. |
| Russian | 25 | `_ENU` | The locale overlay contains `CityNames_ENU.txt`, `Location_Names_ENU.txt`, `ShipNames_ENU.txt`, `PirateNames_ENU.txt` in CP1251. New Modern-only variants are `CityNames_UTF8_ENU.txt`, `Location_Names_UTF8_ENU.txt`, `ShipNames_UTF8_ENU.txt`, `PirateNames_UTF8_ENU.txt` (UTF-8, no BOM). | Modern reads the explicit `*_UTF8_ENU.txt` variants with `ReadUtf8TextAsset`; on failure it may retry the distinct existing CP1251 `*_ENU.txt` file through the unchanged legacy reader. |
| Dutch | 4 | `_NLD` | `CityNames_NLD.txt`, `ShipNames_NLD.txt`, `Location_Names_NLD.txt`, `PirateNames_NLD.txt`; no matching source files were inventoried in the pinned repositories, so encoding is unverified | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| English UK | 7 | `_ENG` | `CityNames_ENG.txt`, `ShipNames_ENG.txt`, `Location_Names_ENG.txt`, `PirateNames_ENG.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| French | 13 | `_FRA` | `CityNames_FRA.txt`, `ShipNames_FRA.txt`, `Location_Names_FRA.txt`, `PirateNames_FRA.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| German | 17 | `_DEU` | `CityNames_DEU.txt`, `ShipNames_DEU.txt`, `Location_Names_DEU.txt`, `PirateNames_DEU.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| Italian | 23 | `_ITA` | `CityNames_ITA.txt`, `ShipNames_ITA.txt`, `Location_Names_ITA.txt`, `PirateNames_ITA.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| Portuguese | 30 | `_PTG` | `CityNames_PTG.txt`, `ShipNames_PTG.txt`, `Location_Names_PTG.txt`, `PirateNames_PTG.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| Brazilian Portuguese | 31 | `_PTB` | `CityNames_PTB.txt`, `ShipNames_PTB.txt`, `Location_Names_PTB.txt`, `PirateNames_PTB.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |
| Spanish | 36 | `_ESP` | `CityNames_ESP.txt`, `ShipNames_ESP.txt`, `Location_Names_ESP.txt`, `PirateNames_ESP.txt`; external resource encoding not inventoried | Preserve the existing `TextFileStream` + `ReadNameLine` path unchanged |

For the un-inventoried language/resource pairs, “preserve the legacy reader” is deliberate compatibility behavior, not a new encoding claim: `TextFileStream` keeps its existing narrow/wide selection, and `ReadNameLine` continues to use `ReadLineWide` plus the existing CRT narrowing path when `m_bWide == 1`, or raw narrow `ReadLine` otherwise. Do not redirect those files to `ReadUtf8TextAsset`, rename them, or remove the wide-file path in this package. Before any such locale is migrated later, add a source-backed row declaring the exact filename, encoding, and reader.

- The four Russian resources currently present in `localization/ru/` are CP1251. `tools/localization/build_name_lists.py` already builds them from UTF-8 1C source data and fails when a character cannot be represented in CP1251. Extend it to emit the four exact Modern variants named in the table as UTF-8 without BOM, while leaving the existing CP1251 output paths and bytes unchanged. The builder must validate the full input set before replacing outputs, so a failed conversion does not leave a partially updated resource set.
- Do not generate CP1251 “companions” for all languages. The pinned English base name resources remain UTF-16 LE with BOM and keep the existing `TextFileStream` wide-mode route. Do not modify the resources submodule in this package.
- For Russian, the Modern loader must use the explicit route in the table, parse UTF-8 without interpreting its bytes as a legacy code page, then perform a strict, explicit conversion only when populating the existing `NameRecord::text` compatibility fields. English US and Canada stay on the existing `TextFileStream` wide-mode path described in the table; do not redirect them to `ReadUtf8TextAsset`.
- **Transactional failure behavior:** parse each complete name-list file into temporary records, validate its structure and all conversions, and publish the table only after the whole file succeeds. If the Russian Modern UTF-8 file is missing, malformed, structurally invalid, or contains a scalar not representable in the configured legacy code page, log a warning containing the language, exact primary path, and failure stage/reason, then retry the corresponding distinct existing Russian CP1251 path through the unchanged `TextFileStream`/`ReadNameLine` compatibility route. Do not mix rows from the failed UTF-8 file with the fallback file. For English US and English Canada, preserve the existing `TextFileStream` wide-mode route for the pinned UTF-16 LE resources; this package adds no UTF-8 attempt, new UTF-16 reader, or encoding fallback for those rows. For every other language, leave the current reader path unchanged and do not add an unverified UTF-8 primary or fallback. If the Russian CP1251 fallback is absent or invalid too, propagate a hard name-table initialization failure to game startup (add explicit status/error propagation if the current call chain has no suitable mechanism) before gameplay can read the arrays; do not continue with an empty or partially populated table.
- Preserve line order, headers/comments, trimming, blank-line behavior, and gender/plural metadata.
- Leave the existing P64X schema and UTF-8 name-store model unchanged. The store continues to cover player name, city names and player-ship names only; do not silently expand it to `Location_Names`, `PirateNames`, or the general `ShipNames` table. Ensure city-name initialization still produces the same configured-code-page bytes that the existing P64X reconciliation expects, and verify no valid UTF-8 store value is overwritten by a legacy mirror.
- This is an explicit import/compatibility-boundary migration, not yet full UTF-8 runtime storage for all name tables. A future full migration must introduce typed table storage and migrate every consumer before removing this boundary.
- Tests must prove UTF-8/legacy output equivalence for all representable Russian entries, exact output filenames, no BOM/NUL/malformed data in generated Russian UTF-8 variants, strict failure for unrepresentable scalars, generator all-or-nothing behavior, Russian Modern/oracle selection and fallback, unchanged routing for every non-Russian language (including English US/Canada using the pinned UTF-16 LE resources through the existing `TextFileStream` wide `ReadLineWide` path), metadata/order preservation, and city-name P64X save/load behavior.
- Dependencies: PR #86 (UTF-8 names store/P64X), PR #95 (explicit UTF-8 asset reader), PR #99 (strict UTF-8/CP1251 resource-pair generation pattern), plus the existing explicit `PIRATES_LEGACY_CODEPAGE` conversion contract.

This specification was originally documented with Package A in PR #104. Package C was subsequently implemented in PR #111. The full in-memory UTF-8 migration of name consumers is a separate future package and must not be confused with this completed resource-import boundary.

### 20.5. Recommended sequence after the consumer migrations

This queue reflects main at `3633002de7babedabe6c00bdb3363a232d1f5a2e`. PR #129 extends the production-linked name-lifecycle harness with collision regressions; its exact scope and limitations are recorded below and in `docs/name-lifecycle-audit.md`.

#### Production-linked name-lifecycle coverage

The CTest group `game.utf8_name_lifecycle.*` contains nine separate-process scenarios compiled against the production `Utf8Names.cpp`, `Utf8NamesStore.cpp`, `GameState.cpp`, `NameTables.cpp`, `SaveGame.cpp`, `P64XSaveExtension.cpp` and codec implementations.

| Test | Verified production path | Explicit limitation |
|---|---|---|
| T1 — Signup | Reset, city-table publication and production pre-save reconciliation through `SaveGame` | Does not execute full `BeginSignupSheet`, world generation or the complete signup route |
| T2 — QuickStart | Name-table loading and `NamePlayerShipsRevenge` lazy initialization | Does not execute full `MMA_QuickStart` / `InitializeGameData` |
| T3 — Save/load | Save→Load→Save→Load round-trip of all 137 UTF-8 names and tag-4 payload | Does not exercise the complete career-creation/rename user journey |
| T4 — Failed save | Production save preparation rejects an invalid/oversized name before opening the destination | UI popup presentation is stubbed |
| T5 — Fleet operations | Production `CaptureShip` and `RemoveShipFromFleet` with all eight slots | Does not cover every possible fleet/capture permutation |
| T6 — Flagship | Production `MakeFlagship(2)` with UTF-8 and legacy mirror checks | Other indices, including `MakeFlagship(0)`, are not covered |
| T8 — R4 remove collision | Production `RemoveShipFromFleet(0)` moves colliding em-dash/hyphen names through `MoveUtf8PlayerShipName`; reconciliation preserves the destination identity | Covers the audited wrapper path and collision fixture, not hypothetical future mutations that bypass the wrapper |
| T9 — R4 flagship collision | Production `MakeFlagship(2)` preserves the promoted name, old flagship UTF-8 identity and legacy metadata; reconciliation retains both names | Covers the tested flagship-promotion path, not every possible flagship index or mutation path |
| T14 — Failed reset | Failed legacy reset clears prior UTF-8 career data and next save is refused | Broader failed-load caller contract remains outside this harness |

R3 is verified at the final reconciliation boundary, not as an assertion that no transient stale city-store state exists between reset and publication. **R4's audited production paths are now covered:** PR #129 adds real `RemoveShipFromFleet(0)` and `MakeFlagship(2)` collision scenarios; both pass native CTest and the PR is merged. The tests establish that the current wrappers preserve distinct UTF-8 identities and metadata despite equal CP1251 projections. They do not make legacy projection injective: future fleet mutations must continue to use the matching UTF-8 synchronization wrappers. R5's new-entry pipe path was fixed by #114; pre-existing pipe-containing save description/load behavior remains a separate compatibility edge.

#### Recommended sequence

1. **R4 wrapper-contract regression — complete in PR #129.** Production-linked tests cover `RemoveShipFromFleet(0)` and `MakeFlagship(2)` with distinct UTF-8 names sharing a CP1251 projection; both pass. Keep the wrapper invariant documented and tested. Do not change reconciliation unless a future production path bypassing the wrappers demonstrates a real identity loss.
2. **Formatter Package 3 implementation.** Use the completed PR #122 inventory. Package 2 is complete (#123, #124); split implementation into 3A (TradeScreen/Shipwright) and 3B (VisitTown), retaining the separately scoped prize-ship, refusal-string and DivideLoot work.
3. **Remaining lifecycle decisions.** Define R3 publication timing, R6 second-career metadata, R7 champion persistence and R9 failed-load caller behavior before changing production contracts.
4. **Remaining text groups and full name-table storage.** Keep EventLog, quests, combat/minigames, narrative intro dialogue and universal typed table storage as separate packages. Do not fold SaveGame description formatting into formatter packages.
5. **Fonts and original-executable interoperability.** Keep the current legacy `.fnt` path unless a missing-glyph requirement is demonstrated. Treat P64X compatibility with the original executable as a separate oracle experiment.

docs/utf8-migration-audit.md is the current ledger; the detailed reports in docs/ preserve source-level evidence and test plans.


### 20.6. Migration invariants

The following remain mandatory throughout the remaining work:

- No global typedef or semantic change to String / WideString.
- No heuristic encoding detection and no implicit UTF-8-to-CP1251 conversion.
- No change to runtime string hashes, token expansion order, or catalogue schema.
- No change to legacy save core bytes, tag 0–3 meanings, FPK identifiers/CRCs, or binary resource layouts.
- UTF-8 values are validated at import/input boundaries and remain explicitly typed until a named compatibility conversion is required.
- Output/store updates are transactional: failed validation or malformed optional extension data must not publish partial state.
- Every resource family declares its Modern and matching-build encoding/path explicitly.
- Tests compile production implementations and preserve the legacy regression suite.



## 21. Cross-audit results and next implementation priorities

**Audit baselines:** Analyst 1 and Analyst 2 used current `main` `f5ee0c5a000a922c2d6a4d9f387b8c30fa2cca3d`; Analyst 3 used the same current main; Analyst 4 used the earlier PR #107 baseline `127238952d6906f9800ae90d0e76251304fdc0f0`.  
**Resources baseline:** `9670b872380232611887a65837e1841314b07fe7`.  
**Scope:** four read-only audits covering formatter consumers, Unicode fonts, Windows text input, and the production UTF-8-name/P64X lifecycle. No audit changed source code. Findings below distinguish confirmed source observations from risks requiring runtime reproduction.

### 21.1. Tokenized formatter: Packages 1 and 2 migrated; Package 3 inventoried

The pre-consumer-migration inventory counted **1,431 g_textFormatter.SetText / AppendText call sites across 64 source files**. That number is a historical static inventory, not a live remaining-work count: migrated call sites retain their legacy formatter calls as compatibility fallbacks, so a mechanical scan still finds those calls. Track logical migrated operations and intentionally excluded sites separately.

**Formatter Package 1 is complete:** 146 active migrations across nine files (PRs #115 and #119); 13 candidate sites remain legacy/frozen by design.

**Formatter Package 2 is complete:** 209 active migrations across seven files in PRs #123 and #124. Group A migrated 118 active operations from 120 raw source calls in CareerScreen.cpp, StatusScreen.cpp, FleetStatusScreen.cpp and MapScreen.cpp. Group B migrated 91 active operations from 92 raw source calls in RetirementScreen.cpp, HallOfFame.cpp and OverworldHud.cpp. Three source operations remain intentionally excluded. Six additional checked buffer appends handle Map space/newline fragments and Hall of Fame paragraph separators; these are output-safety operations, not additional migrated source calls.

**Formatter Package 3 is inventoried, not implemented:** PR #122 records 325 raw operations (200 SetText, 125 AppendText) across seven town files. Package 2 is complete (PRs #123, #124), so Package 3 is no longer blocked by Package 2; implementation can proceed from the existing inventory.

The formatter's translation contract has constraints that must survive migration:

- Catalogue lookup hashes the expanded source in the configured legacy code page using the existing signed-byte recurrence. Do not hash the UTF-8 display bytes.
- `__VAR` values are expanded before source-key hashing. The Russian catalogue includes dynamic variants; fragment-by-fragment `AppendText` calls also matter because each fragment is translated independently.
- `Utf8FormatArgument::Name` requires a deliberate CP1251/CP1252-to-UTF-8 bridge from `NameRecord::text`, preserving `gender` and `plural`. Do not use the font-oriented `Cp1251::EncodeCodePoint` as a display decoder or fold Ё/ё.
- `OnTextFormatted` runs only in the legacy formatter. A migration must preserve or explicitly replace pirate-day and Canadian-English decorations.
- Save-slot descriptions are persisted in legacy save headers and restored through a pipe-delimited parser. Keep SaveGame description formatting on the legacy path until a separate compatibility design exists.
- **Output-buffer contract:** `FormatUtf8` and `FormatUtf8Literal` return owning UTF-8 output but do not mirror it to `g_strBuffer` or `m_output`. Consumers that draw/measure `g_strBuffer` must perform an explicit bounded, NUL-terminated copy before use; preserve `g_savedStrBuffer` save/restore and do not change `WinMain.cpp:1190-1192` wiring.
- **Literal API contract:** use `FormatUtf8Literal` only for ASCII literals with no `@`. For non-ASCII literals use `FormatUtf8(source, {}, out)` because the literal API hashes raw UTF-8 bytes while the real catalogue uses the configured legacy-code-page key. The new APIs reject stray `@` tokens where the legacy path passed them through.
- **Side effects:** new APIs do not call `OnTextFormatted`; explicitly preserve legacy English pirate-day and Canadian-English decorations where applicable. Russian is unaffected by these English-only decorations.
- **Other compatibility differences:** new resolver is stricter about argument-kind mismatches and list bounds; it supports reusable multi-digit placeholders where legacy handling was single-use/single-digit. `LookupUtf8` is TSV-specific; do not assume it translates legacy `.STR` catalogues for other locales.

The original rollout plan has now been partly completed:

| Package | Scope | Result | Remaining risk |
|---|---|---|---|
| Formatter 1 | Options/menu chrome across nine files | **Complete:** 146 active migrations; 13 candidate sites remain legacy/frozen (PRs #115, #119) | Retained compatibility fallbacks and frozen save/markup/shared sites |
| Formatter 2 | Career/status/fleet/map/retirement/Hall of Fame/top-pirate screens | **Complete:** 209 active migrations across seven files (PRs #123, #124) | Visual runtime smoke test remains outstanding; legacy NameRecord is still the source at the compatibility boundary |
| Formatter 3 | Town menu, governor, tavern, town leaders, shipwright, trade and gossip | **Inventory complete:** 325 raw source operations across seven files (PR #122); implementation unblocked after Package 2 (#123, #124) | Higher; long conversations, fragment hashing, menu-line parsing and append-chain behavior |

Defer EventLog (148 calls; fragment hashing and 72-column wrapping), quests, combat/minigame text and SaveGame descriptions until Package 3 is stable. The audit also identified nine residual legacy Pirateopedia chrome sites; the migrated article path does not imply every Pedia label has moved.

### 21.2. Unicode fonts: no shipped or requested `.ufnt` assets at the audited pin

The font audit inspected the complete resources tree at the pinned commit and reported:

- No `.ufnt` descriptors, `*_ufnt.dds` atlases or Unicode-font texture assets in that tree.
- No runtime `.ufnt` requests in `src/`; the active game requests five legacy font families (default/HUD, three menu fonts, signup font).
- The five Russian legacy font overlays contain 188 glyph records each and include real Ё/ё artwork. The corresponding base fonts contain 186 records. This corrects the older feature-document statement that the Russian fonts lack Ё/ё.
- The legacy `.fnt` path already supports UTF-8 code-point iteration through the CP1251 font-slot bridge. Therefore, wiring `.ufnt` does not by itself solve the current Russian glyph needs or add new artwork.
- The audit found asset anomalies in dormant fonts and legacy descriptor records. Do not build new assets around the dormant gold fonts without validating those records.

A descriptor-only subtitle pilot reusing the existing Russian default-font atlas is possible as a loader/selection smoke test, but it requires a duplicate atlas under the `_ufnt` texture namespace and adds no glyph coverage. It is optional, not the next migration blocker.

**Analyst 4 conclusion:** current `.fnt` plus CP1251 font-slot bridge is sufficient for audited active Russian/English screens; five active Russian overlays have 188 glyph records and Ё/ё artwork, while base fonts have 186. The report recommends Option A (keep `.fnt`; `.ufnt` is premature and adds no current glyph coverage). It reports a complete glyph-demand scan, but does not include raw frequency tables or a standalone scan artifact, so the scan is not independently reproducible from the submitted report alone. Remaining gaps include visual pixel-regression coverage, combining-mark/grapheme behavior, ZWJ/emoji and complex shaping; these are not current RU/EN blockers. See `docs/unicode-font-audit.md`.

### 21.3. Windows input audit: historical findings, explicitly out of scope

**Project scope decision (2026-12-24):** `pirates-archlinux` targets Linux/Arch only. There is no Windows environment and there will be no Windows build, runtime, CI, compatibility target, or Windows-specific implementation work. The findings below are retained only as historical audit material; they are not defects to fix, acceptance criteria, or future work. Do not assign Windows input, UTF-16 windowing, IME, clipboard, ACP, or Windows CRT tasks.


The Windows audit found the Windows x64 path still uses an ANSI window and an untagged, single-slot `WM_CHAR` latch. The existing name editor is byte-oriented and append/backspace-only. There is no native surrogate-pair assembly, IME composition handling, clipboard support or cursor/selection editing equivalent to SDL/Linux.

The SDL/Linux path already provides the reusable design: tagged Unicode scalars, an ordered queue, `Utf8TextEditor`, composition display and UTF-8 clipboard handling. The Windows project already compiles the UTF-8 text/store/codec/P64X core, so this is primarily an input-front-end and UI-guard migration, not a new save schema.

Important Windows-specific risks identified:

- System ACP and `PIRATES_LEGACY_CODEPAGE` are independent. If the Windows system ACP differs from the build's legacy code page, bytes typed by the ANSI path may be decoded as the wrong characters when synchronized into the UTF-8 store.
- `PIRATES_LEGACY_CODEPAGE` is currently defined specifically for `Utf8Names.cpp` in the Windows project, while the future Modern editor's mirror encoder in `NewGame.cpp` also depends on it. Enabling that editor without making the macro consistent across translation units can make encoder and decoder disagree.
- Locale-dependent `isalnum` and CRT `%S` conversions remain unsuitable as Unicode contracts.
- The Pedia Windows index path also interprets an ACP byte as CP1251.
- The existing Windows headless input verb is byte-based and cannot inject supplementary Unicode for automated tests.

Recommended implementation order: Windows-native characterization tests; a tagged scalar queue and surrogate handling; a Unicode window/message path; IME pre-edit and commit handling; activation of the existing Modern editor with explicit UTF-16 clipboard conversion; project-wide legacy-code-page definition; then Windows-native CI and manual IME validation. Do not change `String` / `WideString` semantics or P64X schema as part of this work.

### 21.4. UTF-8 name store and P64X: production lifecycle risks

The lifecycle audit confirms a two-layer design:

- Legacy `NameRecord` globals remain the source for game UI/gameplay and most formatter tokens.
- The UTF-8 store is used by name editors, selected fleet operations and P64X persistence. Synchronization occurs through `src/game/Utf8Names.cpp` wrappers.

The audit found the following risks:

| ID | Finding | Confidence / priority |
|---|---|---|
| R1 | Windows legacy-editor reseeding can overwrite the authoritative UTF-8 name through the lossy legacy mirror. | Historical Windows-only finding; explicitly out of scope and not actionable for this Linux/Arch-only project |
| R2 | If `EnsureUtf8NamesInitialized` or `ReconcileUtf8NamesWithLegacy` fails during save, the tag-4 payload cannot be written. | **Fixed by PR #109**: Modern `SaveGame` validates/prepares UTF-8 names before `FM_Write`, reports failure and leaves an existing save untouched; `P64XSaveExtension::Write` encodes before writing MAGIC. Production call-chain execution is still missing from tests. |
| R3 | Signup reset precedes city-table publication; `PublishCityNames` writes legacy globals, while UTF-8 city slots are repaired later by reconciliation during save. | Confirmed in source; latent with current validated/legacy-representable tables and no identified intervening UTF-8 city-table consumer. QuickStart initializes after city loading. Production timing tests are missing. |
| R4 | Reconciliation matches moved ship slots by legacy byte projection; distinct UTF-8 values with identical CP1251 projections can be mis-associated if wrappers are bypassed. | **Production wrapper paths covered by merged PR #129.** U+2013/U+2014 and ASCII hyphen can share the CP1251 `0x2D` projection. Native tests execute real `RemoveShipFromFleet(0)` and `MakeFlagship(2)`, verify the wrapper-synchronized UTF-8 identities and legacy metadata, then reconcile successfully. No reconciliation algorithm change was needed. The residual invariant is that future fleet mutations must use the corresponding UTF-8 wrappers. |
| R5 | The legacy save description uses `|` as a delimiter, and `LoadSavedGame` tokenizes on it. | **New-entry path fixed by PR #114.** Modern player-name key input, clipboard paste and store-boundary validation reject U+007C; ship-name input remains unchanged. `tests/test_player_name_pipe.py` compiles the production rules/store/codec/P64X code under CP1251 and CP1252 and verifies filter, store and tag-4 round-trip behavior. The test does not execute the complete `SaveGame.cpp` description/load chain; pre-existing imported saves containing `|` remain a legacy compatibility edge to characterize before any further change. |
| R6 | Ship rename and `NamePlayerShipsRevenge` metadata handling can leave gender/plural values zeroed or stale across renames and a second career in the same process. | Confirmed by source; medium |
| R7 | Hall-of-Fame champion persistence remains legacy-byte-only, so a player name outside the legacy repertoire is not preserved there. | Confirmed by source; medium |
| R8 | `MakeFlagship(0)` may hit a degenerate path and desynchronize name state, but the audit did not establish that the call is reachable. | Unconfirmed reachability; do not treat as a defect until proven |
| R9 | `LoadSavedGame` can report success after the legacy load path has already marked the load unsuccessful, leaving partially restored state for later synchronization/save. | Confirmed inherited behavior; high, broader than UTF-8 |

The remaining name-lifecycle coverage gaps are outside the R4 fleet paths: full `SaveGame.cpp` reset/reconcile/write/read journeys and caller behavior after failed loads still need separate work. PR #129 now compiles and drives the production `Utf8Names.cpp` wrappers and `GameState.cpp` fleet operations for the two audited collision scenarios.

### 21.5. Current follow-up work queue

This queue is updated for main at `3633002de7babedabe6c00bdb3363a232d1f5a2e`. Packages A–C (#104, #107, #111), P64X save-failure propagation (#109), Formatter Package 1 (#115, #119), Formatter Package 2 (#123, #124), the production-linked name-lifecycle harness (#116), and the R4 collision regressions (#129) are merged. Formatter Package 3 has a merged read-only inventory (#122); implementation assignments 3A, 3B and the separate IntroScene package are now in progress.

**R4 collision regression — complete.** PR #129 is merged. Both production-linked collision cases pass; the tests verify the current wrapper contract without changing the reconciliation algorithm. Any future fleet mutation that bypasses the matching UTF-8 wrapper must add equivalent production-path coverage.

**Priority 1 — Formatter Package 3 implementation.** Package 2 is complete (PRs #123, #124). Use the existing PR #122 inventory and the finalized 3A/3B specifications; keep prize-ship dialogue, shared refusal strings and DivideLoot separately scoped.

**Priority 2 — Remaining lifecycle decisions.** Define the R3 city publication invariant, R6 second-career metadata, R7 champion persistence and R9 failed-load caller contract before changing production behavior. Keep the R5 pre-existing-save delimiter case as a compatibility characterization, not a reintroduction of the already-fixed new-entry input bug.

**Priority 4 — Full UTF-8 name-table runtime migration.** PR #111 completed UTF-8 Russian resource import, not universal UTF-8 table representation. Inventory every affected reader, writer, formatter, gameplay consumer and persistence boundary before introducing typed UTF-8 table storage or removing the `NameRecord::text` compatibility projection.

**Deferred / no current implementation work:** new font-format adoption (current legacy `.fnt` path remains preferred); Windows input/IME/ACP (out of scope); original-executable P64X interoperability (separate oracle experiment); EventLog, quests, combat/minigames and narrative intro text (separate consumer packages).

**Global platform and test rule:** Linux/Arch is the only supported project target. Preserve legacy save core bytes, P64X tag 0–4 meanings/schema, runtime hashes, token order, `String`/`WideString` semantics and transactional publication.

## 22. Consolidated findings from the four follow-up reports

**Current main baseline:** `3633002de7babedabe6c00bdb3363a232d1f5a2e` (includes merged R4 regression PR #129).  
**Resources submodule:** `9670b872380232611887a65837e1841314b07fe7`.  
**Project target:** Linux/Arch only.  
**Detailed evidence:** `docs/name-lifecycle-audit.md`, `docs/formatter-package-1-inventory.md`, `docs/formatter-package-3-inventory.md`, `docs/formatter-compatibility-audit.md`, `docs/unicode-font-audit.md`.

### 22.1. Completed implementation packages

| Package | Status | PR |
|---|---|---|
| Typed UTF-8 tokenized formatter API | Complete | #104 |
| TextFileStream safety | Complete | #107 |
| P64X save failure propagation | Complete | #109 |
| Russian UTF-8 name-table resource import | Complete | #111 |
| Formatter Package 1 consumers | Complete: 146 active migrations; 13 candidate sites retained legacy/frozen | #115, #119 |
| Formatter Package 2 consumers | Complete: 209 active migrations across seven files; three source exclusions retained | #123, #124 |
| Formatter Package 3 source inventory | Complete: read-only inventory of 325 operations across seven town files; implementation assignments 3A/3B in progress | #122 |
| R4 name-projection collision regression | Complete: production-linked RemoveShipFromFleet and MakeFlagship scenarios; wrapper invariant verified | #129 |

Do not reassign the completed implementation packages. The Package 3 inventory is complete, but its implementation remains open; other remaining work concerns production-level coverage or new migration stages.

### 22.2. Current name-storage and persistence model

- P64X tag 4 stores **137 UTF-8 strings**: player name, 128 city names and 8 player-ship names. Schema v1 carries no gender/plural metadata. Codec limits and CRC validation are enforced.
- Legacy `NameRecord` globals remain the active gameplay/UI representation for most name consumers. `Utf8Names.cpp` wrappers synchronize UTF-8 store values with legacy byte projections and snapshots.
- PR #111 adds four Modern Russian UTF-8 resources for city, location, ship and pirate name tables. Complete files are staged and validated before publication; strict configured-code-page conversion occurs when filling `NameRecord::text`; original CP1251 resources remain as fallback. Failure of both primary and fallback propagates to startup.
- This does **not** mean every table is stored as UTF-8 in memory. General location, ship and pirate tables still feed legacy `NameRecord` values. P64X remains limited to player/city/player-ship values.
- English US and English Canada retain the existing UTF-16 LE BOM `TextFileStream` wide-reader route at the pinned resource snapshot. Other un-inventoried locale routes remain unchanged; do not infer or normalize their encodings.
- Original-executable behavior when loading or resaving a modern tag-4 save remains experimentally unverified.

### 22.3. Name lifecycle risks and test priorities

| Finding | Current disposition |
|---|---|
| R2 — tag 4 omitted after Ensure/Reconcile failure | Fixed by #109; production `SaveGame.cpp` integration test remains missing |
| R3 — signup city store predates city-table publication | Confirmed but latent; test Signup vs QuickStart and define publication invariant |
| R4 — moved slots matched through legacy byte projections | Different UTF-8 ship names can share a CP1251 projection. Merged PR #129 adds passing production-linked tests for removal and flagship promotion through the current synchronization wrappers. The audited paths preserve UTF-8 identities and metadata; retain the wrapper invariant for future fleet mutations. |
| R5 — `|` in player name truncates legacy description mirror | Newly entered player names are protected by #114's input/store validation; the full `SaveGame.cpp` path for legacy saves already containing `|` remains untested |
| R6 — gender/plural metadata across rename/flagship/second career | Store has no metadata; define intended invariant and test before changing |
| R7 — Hall of Fame persists only legacy name projection | Current limitation; normal input is legacy-representable; make explicit compatibility decision |
| R8 — `MakeFlagship(0)` | Assessed as dead/unreachable from current callers; whole-source writer/caller check remains; no active fix |
| R9 — failed full load may still report success | Inherited broader behavior; test callers and consult original-executable oracle before altering contract |
| R1 — Windows legacy-editor issue | Out of scope under Linux/Arch-only project policy |

The detailed lifecycle audit proposes T1–T14. Tests should compile and execute production implementations, stubbing only engine/platform boundaries. Existing codec/store tests and source-text ordering assertions are not substitutes for the actual `Utf8Names.cpp`, `GameState.cpp`, `NameTables.cpp` and `SaveGame.cpp` flows.

### 22.4. Formatter consumer migration contract

- The pre-consumer-migration static inventory counted **1,431** g_textFormatter.SetText/AppendText call sites across **64 files**. Do not subtract migrated counts from this static total mechanically: old calls remain in the code as legacy compatibility fallbacks.
- **Formatter Package 1 — complete:** 159 candidate operations across nine files; 146 active migrations, 13 intentionally legacy/frozen. Group A is OptionsMenu.cpp (114 active); Group B is MainMenu.cpp, WinMain.cpp, Gamepad.cpp, LogScreen.cpp, LoadSaveMenu.cpp, MessageBox.cpp and HudDraw.cpp (32 active). Frozen/shared sites include save-entangled calls and PauseMenu.cpp.
- **Formatter Package 2 — complete:** seven files, 212 raw source formatter operations, 209 active migrations and three intentional exclusions. Group A: CareerScreen.cpp (50/51), StatusScreen.cpp (15/15), FleetStatusScreen.cpp (14/15), MapScreen.cpp (39/39). Group B: RetirementScreen.cpp (30/31), HallOfFame.cpp (43/43), OverworldHud.cpp (18/18). The extra checked appends in Map and Hall of Fame are buffer-safety separators, not new migrated source operations. The migration uses Utf8FormatName::TryCreate to preserve name gender/plural metadata.
- **Formatter Package 3 — inventoried:** 325 source operations (200 SetText, 125 AppendText) across TownMenu.cpp (43), TradeScreen.cpp (28), Tavern.cpp (84), Governor.cpp (83), Shipwright.cpp (19), TownGossip.cpp (10) and TownLeaders.cpp (58). PR #122 is documentation-only; implementation remains pending.
- IntroScene.cpp (6 narrative sites), EventLog, quests, combat/minigame text, residual Pirateopedia chrome and SaveGame description formatting remain separate scopes.

Binding constraints:

1. New formatter APIs do not update `g_strBuffer` or `m_output`. Explicitly copy UTF-8 output into `g_strBuffer` using bounded, NUL-terminated logic before drawing/measuring. Preserve `g_savedStrBuffer` save/restore. Do not change `WinMain.cpp:1190-1192`.
2. `FormatUtf8Literal` is for ASCII-only literals with no `@`. For non-ASCII literals use `FormatUtf8(source, {}, out)`; the literal API hashes raw UTF-8 bytes while the actual catalogue uses the configured legacy-code-page key.
3. `FormatUtf8` has strict failure behavior. Check its return value and provide deliberate fallback; never publish partial output.
4. New APIs do not call `OnTextFormatted`. Preserve English pirate-day and Canadian-English decorations if a migrated consumer depends on them.
5. Preserve `<A>`/`<B>` pad markup verbatim. Do not change `ChoosePrompt`, `PauseMenu.cpp`, `PadGlyphs.h`, renderer encoding detection or `text.ini` in Package 1.
6. Do not mix UTF-8 formatter output with legacy `strcat` fragments or save-description/key buffers. Keep all 13 specified legacy sites byte-compatible.
7. `LookupUtf8` is TSV-specific; do not assume it replaces legacy `.STR` translation for other locales.

### 22.5. Font and rendering decision

- Analyst 4 reports five active legacy `.fnt` font families; no runtime `.ufnt` requests or `.ufnt` assets at resources pin `9670b872…`.
- Five Russian overlays have 188 glyph records including Ё/ё; base fonts have 186.
- Recommendation: **Option A** — keep `.fnt` and the Unicode-aware CP1251 font-slot bridge. Do not wire `.ufnt` or create new atlases without a demonstrated glyph requirement.
- Rendering/editor behavior is code-point-aware, not grapheme-cluster-aware. Combining marks, ZWJ emoji and complex shaping are unsupported; current RU/EN requirements are assessed as not needing them.
- The report says a complete glyph-demand scan was performed but omits raw per-character frequencies or a standalone scan artifact. Treat the conclusion as an analyst finding, not an independently reproduced result.

### 22.6. Cross-cutting invariants

- No global `String`/`WideString` semantic changes.
- No heuristic encoding detection or implicit UTF-8-to-CP1251 conversion.
- Keep runtime source-key hashing, signed-byte recurrence and token expansion order unchanged.
- Do not change legacy save core bytes or P64X tag 0–4 meanings/schema.
- Keep typed UTF-8 values explicit until a named, strict legacy compatibility conversion is required.
- Stage and validate full resource/store updates before publication.
- Preserve original resources and explicit per-language/per-resource encoding routes.
- Linux/Arch only; Windows and IME work remain out of scope.
- Tests for changed behavior must compile and exercise production implementations; CI and source-text assertions alone do not establish runtime correctness.

### 22.7. Report index

| Report | Main contribution |
|---|---|
| `docs/name-lifecycle-audit.md` | Current name lifecycle, R1–R9 status, missing production coverage and T1–T14 test matrix |
| `docs/formatter-package-1-inventory.md` | Exact call counts, file-by-file inventory and disjoint Group A / Group B ownership |
| `docs/formatter-package-3-inventory.md` | Read-only Package 3 source inventory, token metadata, dynamic inputs and append-chain ownership |
| `docs/formatter-compatibility-audit.md` | Legacy/new API differences, hashing, buffer/side-effect hazards and compatibility test matrix |
| `docs/unicode-font-audit.md` | Active font/glyph findings and recommendation to defer `.ufnt` |

The detailed reports and package inventories are preserved separately with baseline notes where needed. This section is the maintainer synthesis; use each report for source references, test cases and exact file ownership.
