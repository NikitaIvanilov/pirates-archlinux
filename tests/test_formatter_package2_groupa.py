from __future__ import annotations

import ast
import re
import unittest
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
GROUP_A = {
    "src/ui/CareerScreen.cpp": (51, 47, 4),
    "src/ui/StatusScreen.cpp": (15, 11, 4),
    "src/ui/FleetStatusScreen.cpp": (15, 15, 0),
    "src/ui/MapScreen.cpp": (39, 32, 7),
}
EXCLUDED_CALLS = {
    "src/ui/CareerScreen.cpp": ('g_textFormatter.SetText("Marquis Montalban");',),
    "src/ui/FleetStatusScreen.cpp": (
        'g_textFormatter.SetText("@SHIPTYPE \'", g_ships[ship].type);\n'
        "    strcat(g_strBuffer, g_playerShipNames[ship].text.m_chars);",
    ),
}


def _scan_calls(
    source: str,
    call_pattern: str = r"g_textFormatter\.(SetText|AppendText)\s*\(",
) -> list[dict[str, object]]:
    """Find C++ calls and split arguments without being fooled by nesting."""
    calls: list[dict[str, object]] = []
    pattern = re.compile(call_pattern)
    position = 0

    while match := pattern.search(source, position):
        opening = source.find("(", match.start())
        depth = 0
        state = "code"
        escaped = False
        raw_end = ""
        argument_start = opening + 1
        arguments: list[str] = []
        index = opening + 1

        while index < len(source):
            char = source[index]
            following = source[index + 1] if index + 1 < len(source) else ""

            if state == "raw":
                if source.startswith(raw_end, index):
                    state = "code"
                    index += len(raw_end) - 1
            elif state == "line_comment":
                if char == "\n":
                    state = "code"
            elif state == "block_comment":
                if char == "*" and following == "/":
                    state = "code"
                    index += 1
            elif state in ("string", "character"):
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif (state == "string" and char == '"') or (
                    state == "character" and char == "'"
                ):
                    state = "code"
            elif char == "/" and following == "/":
                state = "line_comment"
                index += 1
            elif char == "/" and following == "*":
                state = "block_comment"
                index += 1
            elif char == "R" and following == '"':
                delimiter_start = index + 2
                delimiter_end = source.find("(", delimiter_start)
                if delimiter_end < 0:
                    raise AssertionError("Malformed C++ raw string")
                delimiter = source[delimiter_start:delimiter_end]
                raw_end = ")" + delimiter + '"'
                state = "raw"
                index = delimiter_end
            elif char == '"':
                state = "string"
            elif char == "'":
                state = "character"
            elif char in "({[":
                depth += 1
            elif char in ")}]":
                if char == ")" and depth == 0:
                    tail = source[argument_start:index].strip()
                    if tail or arguments:
                        arguments.append(tail)
                    break
                depth -= 1
            elif char == "," and depth == 0:
                arguments.append(source[argument_start:index].strip())
                argument_start = index + 1

            index += 1

        if index >= len(source):
            raise AssertionError("Unterminated formatter call")

        calls.append(
            {
                "method": match.group(1),
                "arguments": arguments,
                "line": source.count("\n", 0, match.start()) + 1,
                "start": match.start(),
            }
        )
        position = index + 1

    return calls


def _format_tokens(format_expression: str) -> list[str]:
    literals = re.findall(r'"((?:\\.|[^"\\])*)"', format_expression)
    joined = "".join(literals)
    return re.findall(r"@([A-Z][A-Z0-9_]*)", joined)


def _cpp_string_value(expression: str) -> str:
    pieces = re.findall(r'"((?:\\.|[^"\\])*)"', expression)
    if not pieces:
        raise AssertionError(f"Expected C++ string literal expression: {expression!r}")
    return "".join(ast.literal_eval('"' + piece + '"') for piece in pieces)


def _normalize_argument(expression: str) -> str:
    typed = re.fullmatch(
        r"Utf8FormatArgument::(?:Number|ListIndex|Character)\((.*)\)",
        expression.strip(),
        re.DOTALL,
    )
    if typed:
        expression = typed.group(1).strip()
        cast = re.fullmatch(r"static_cast\s*<[^>]+>\s*\((.*)\)", expression, re.DOTALL)
        if cast:
            expression = cast.group(1).strip()
    return re.sub(r"\s+", "", expression)


def _modern_format_signatures(source: str, path: str) -> Counter:
    modern_source = _without_helper_namespace(source)
    calls = _scan_calls(modern_source, r"\b(TryGroupAUtf8\w+)\s*\(")
    signatures = Counter()

    for call in calls:
        method = call["method"]
        arguments = call["arguments"]
        format_text = _cpp_string_value(arguments[0])

        if method in ("TryGroupAUtf8SetTokensToBuffer", "TryGroupAUtf8AppendTokensToBuffer"):
            format_arguments = arguments[3:]
        elif method == "TryGroupAUtf8SetNameTokensToBuffer":
            format_arguments = [arguments[1], *arguments[4:]]
        elif method in ("TryGroupAUtf8SetLiteralToBuffer", "TryGroupAUtf8AppendLiteralToBuffer"):
            format_arguments = []
        else:
            format_arguments = arguments[1:]

        # Map's old strcat calls for these two raw fragments are now UTF-8 appends.
        if path == "src/ui/MapScreen.cpp" and format_text in (" ", "\n"):
            continue

        signatures[(format_text, tuple(_normalize_argument(arg) for arg in format_arguments))] += 1

    return signatures


def _legacy_format_signatures(source: str, path: str) -> Counter:
    signatures = Counter()
    for call in _scan_calls(source):
        format_text = _cpp_string_value(call["arguments"][0])
        if path == "src/ui/CareerScreen.cpp" and format_text == "Marquis Montalban":
            continue
        if path == "src/ui/FleetStatusScreen.cpp" and format_text == "@SHIPTYPE '":
            continue
        arguments = tuple(_normalize_argument(arg) for arg in call["arguments"][1:])
        signatures[(format_text, arguments)] += 1
    return signatures


def _trim_utf8_price_title(value: str) -> str:
    # Mirrors the C++ helper: remove complete U+2026 sequences and ASCII dots only.
    while value.endswith("…") or value.endswith("."):
        value = value[:-1]
    return value


def _read_token_types() -> dict[str, str]:
    # The Russian catalogue is a legacy-codepage file; token names and Type
    # declarations are ASCII, so Latin-1 is lossless for this structural read.
    content = (ROOT / "localization/ru/text.ini").read_bytes().decode("latin-1")
    token_types: dict[str, str] = {}
    current: str | None = None
    for line in content.splitlines():
        section = re.match(r"^\s*\[([^\]]+)\]\s*$", line)
        if section:
            current = section.group(1)
            continue
        if current is not None:
            type_match = re.match(r"^\s*Type\s*=\s*(\S+)", line, re.IGNORECASE)
            if type_match:
                token_types[current] = type_match.group(1)
    return token_types


def _without_helper_namespace(source: str) -> str:
    start = source.find("#ifdef PIRATES_MODERN\nnamespace {")
    if start < 0:
        raise AssertionError("Group A Modern helper namespace is missing")
    end_marker = "}  // namespace\n#endif  // PIRATES_MODERN"
    end = source.find(end_marker, start)
    if end < 0:
        raise AssertionError("Group A Modern helper namespace is unterminated")
    return source[:start] + source[end + len(end_marker):]


class FormatterPackage2GroupATest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.sources = {
            path: (ROOT / path).read_text(encoding="utf-8")
            for path in GROUP_A
        }
        cls.token_types = _read_token_types()

    def test_exact_source_inventory_and_exclusions(self) -> None:
        total = 0
        for path, (expected_total, expected_set, expected_append) in GROUP_A.items():
            calls = _scan_calls(self.sources[path])
            set_count = sum(call["method"] == "SetText" for call in calls)
            append_count = sum(call["method"] == "AppendText" for call in calls)
            self.assertEqual((len(calls), set_count, append_count),
                             (expected_total, expected_set, expected_append), path)
            total += len(calls)

            for excluded in EXCLUDED_CALLS.get(path, ()):
                self.assertIn(excluded, self.sources[path], path)

        self.assertEqual(total, 120)
        self.assertEqual(total - len(EXCLUDED_CALLS["src/ui/CareerScreen.cpp"])
                         - len(EXCLUDED_CALLS["src/ui/FleetStatusScreen.cpp"]), 118)

    def test_all_in_scope_source_operations_have_modern_adapters(self) -> None:
        # MapScreen has two additional adapter appends for the existing raw
        # space/newline concatenations; all 118 formatter calls are migrated.
        expected_adapter_calls = {
            "src/ui/CareerScreen.cpp": 50,
            "src/ui/StatusScreen.cpp": 15,
            "src/ui/FleetStatusScreen.cpp": 14,
            "src/ui/MapScreen.cpp": 41,
        }
        total = 0
        pattern = re.compile(
            r"\bTryGroupAUtf8(?:Set|Append)"
            r"(?:Tokens|NameTokens|CharacterNameTokens|Literal)(?:ToBuffer)?\s*\("
        )
        for path, expected in expected_adapter_calls.items():
            body = _without_helper_namespace(self.sources[path])
            actual = len(pattern.findall(body))
            self.assertEqual(actual, expected, path)
            total += actual

        self.assertEqual(total, 120)
        self.assertEqual(total - 2, 118)

    def test_modern_format_strings_and_argument_order_match_legacy_fallbacks(self) -> None:
        total = 0
        for path, source in self.sources.items():
            modern = _modern_format_signatures(source, path)
            legacy = _legacy_format_signatures(source, path)
            self.assertEqual(modern, legacy, path)
            total += sum(modern.values())

        self.assertEqual(total, 118)

    def test_utf8_price_title_trimming_never_removes_a_continuation_byte(self) -> None:
        map_source = self.sources["src/ui/MapScreen.cpp"]
        self.assertIn(r'constexpr char kUtf8Ellipsis[] = "\xE2\x80\xA6";', map_source)
        self.assertIn("TrimUtf8PriceTitle(g_strBuffer);", map_source)
        self.assertIn(r'title.TrimEnd(".\x85");', map_source)

        self.assertEqual(_trim_utf8_price_title("Цены..."), "Цены")
        self.assertEqual(_trim_utf8_price_title("Цены…"), "Цены")
        # UTF-8 for Cyrillic х ends in byte 0x85; it must remain intact.
        self.assertEqual(_trim_utf8_price_title("Порт Х"), "Порт Х")
        self.assertEqual(_trim_utf8_price_title("Торговый флот х"), "Торговый флот х")
        self.assertEqual(_trim_utf8_price_title("Цены…."), "Цены")

    def test_every_source_token_uses_its_catalogue_argument_kind(self) -> None:
        expected = Counter()
        for path in GROUP_A:
            for call in _scan_calls(self.sources[path]):
                format_expression = call["arguments"][0]
                if path == "src/ui/CareerScreen.cpp" and "Marquis Montalban" in format_expression:
                    continue
                if path == "src/ui/FleetStatusScreen.cpp" and "@SHIPTYPE '" in format_expression:
                    continue

                tokens = _format_tokens(format_expression)
                arguments = call["arguments"][1:]
                self.assertEqual(
                    len(tokens), len(arguments),
                    f"{path}:{call['line']} token/argument arity mismatch: {tokens}",
                )
                for token in tokens:
                    self.assertIn(token, self.token_types, f"{path}:{call['line']} @{token}")
                    expected[self.token_types[token]] += 1

        self.assertGreater(expected["__VAR"], 0)
        self.assertGreater(expected["__NUM"], 0)
        self.assertGreater(expected["__CHAR"], 0)
        self.assertGreater(expected["__MALE"] + expected["__PER"], 0)

        actual = Counter()
        name_conversions = 0
        character_name_conversions = 0
        for path, source in self.sources.items():
            modern_body = _without_helper_namespace(source)
            actual["__NUM"] += modern_body.count("Utf8FormatArgument::Number(")
            actual["__VAR"] += modern_body.count("Utf8FormatArgument::ListIndex(")
            name_conversions += len(re.findall(
                r"\bTryGroupAUtf8SetNameTokens(?:ToBuffer)?\s*\(", modern_body
            ))
            character_name_conversions += len(re.findall(
                r"\bTryGroupAUtf8SetCharacterNameTokens\s*\(", modern_body
            ))

        self.assertEqual(actual["__NUM"], expected["__NUM"])
        self.assertEqual(actual["__VAR"], expected["__VAR"])
        self.assertEqual(
            name_conversions + character_name_conversions,
            expected["__MALE"] + expected["__PER"],
        )
        self.assertEqual(character_name_conversions, expected["__CHAR"])

    def test_modern_calls_are_guarded_and_russian_only(self) -> None:
        for path, source in self.sources.items():
            self.assertIn('#include "core/Utf8FormatBuffer.h"', source)
            self.assertIn('#include "core/Utf8FormatName.h"', source)
            stack: list[tuple[str, bool]] = []
            modern_only_identifiers = (
                "utf8PromotionReady",
                "utf8PromotionPrefix",
                "utf8PromotionComplete",
                "utf8MontalbanReady",
                "utf8MontalbanBuffer",
                "utf8StatusBuffer",
            )
            for line_number, line in enumerate(source.splitlines(), start=1):
                stripped = line.strip()
                if stripped.startswith("#endif"):
                    self.assertTrue(stack, f"{path}:{line_number}: unmatched #endif")
                    stack.pop()
                    continue
                if stripped.startswith(("#if ", "#ifdef ", "#ifndef ")):
                    stack.append((stripped, False))
                    continue
                if stripped.startswith("#else") or stripped.startswith("#elif"):
                    if stack:
                        expression, _ = stack[-1]
                        stack[-1] = (expression, True)
                    continue
                if "TryGroupAUtf8" in line or "Utf8FormatName::TryCreate" in line or any(
                    identifier in line for identifier in modern_only_identifiers
                ):
                    self.assertTrue(
                        any("PIRATES_MODERN" in expression and not in_else
                            for expression, in_else in stack),
                        f"{path}:{line_number}: UTF-8 migration escaped Modern guard",
                    )

            self.assertIn("LANGUAGE_RUSSIAN", source)
            self.assertIn("Utf8FormatName::TryCreate(record)", source)

    def test_chains_are_atomic_and_legacy_fallback_is_preserved(self) -> None:
        career = self.sources["src/ui/CareerScreen.cpp"]
        self.assertIn("utf8PromotionPrefix", career)
        self.assertIn("utf8PromotionComplete", career)
        self.assertIn("if (utf8PromotionReady)", career)
        self.assertIn('g_textFormatter.AppendText("(@RANKBONUS in @NATIONALITY ports)\\n"', career)
        self.assertIn("utf8MontalbanBuffer", career)
        self.assertIn("I give you 100,000 gold pieces which are rightfully yours.", career)
        self.assertIn("Among my crew are eight specialists of extraordinary skill", career)

        status = self.sources["src/ui/StatusScreen.cpp"]
        self.assertIn('#include <string.h>', status)
        self.assertIn("utf8StatusBuffer", status)
        self.assertIn("if (!utf8StatusReady)", status)
        self.assertIn('g_textFormatter.AppendText("Your crew of @NUM is @HAPPY."', status)

        map_source = self.sources["src/ui/MapScreen.cpp"]
        self.assertIn("TryGetCityDescriptionUtf8", map_source)
        self.assertIn("char buffer[sizeof(g_strBuffer)]", map_source)
        self.assertIn("strcpy(g_strBuffer, buffer);", map_source)
        self.assertIn('strcpy(savedText, g_strBuffer);', map_source)
        self.assertIn('strcpy(g_strBuffer, savedText);', map_source)

        # The screens still use the same output buffer for draw, measurement and wrapping.
        for source in self.sources.values():
            self.assertIn("DrawHudText(", source)
            self.assertIn("g_strBuffer", source)
        self.assertIn("WordWrap(", career)
        self.assertIn("WordWrap(", status)
        self.assertIn("WordWrap(", map_source)

    def test_city_description_publishes_utf8_only_after_complete_success(self) -> None:
        source = self.sources["src/ui/MapScreen.cpp"]
        start = source.index("static bool TryGetCityDescriptionUtf8(int cityIndex)")
        end = source.index("#endif", start)
        helper = source[start:end]

        # Every append writes into the private scratch buffer. The public HUD buffer
        # is touched only once, after all possible formatting failures have returned.
        self.assertIn("char buffer[sizeof(g_strBuffer)] = {};", helper)
        self.assertEqual(helper.count("g_strBuffer"), 2)
        self.assertIn("return false;", helper)
        commit = helper.index("strcpy(g_strBuffer, buffer);")
        self.assertGreater(commit, helper.rfind("TryGroupAUtf8AppendLiteralToBuffer"))
        self.assertRegex(source, r"if\s*\(\s*TryGetCityDescriptionUtf8\(cityIndex\)\s*\)\s*return;")
        self.assertIn("g_textFormatter.SetText(\"@CITYNAME is @ANATIONALITY city. \"", source)
        self.assertIn("g_textFormatter.SetText(\"@CITYNAME is a @ECONOMY @NATIONALITY @CITYTYPE.\"", source)

    def test_literal_adapter_is_used_only_for_plain_ascii(self) -> None:
        for path, source in self.sources.items():
            helper_body = _without_helper_namespace(source)
            for match in re.finditer(
                r"TryGroupAUtf8(?:Set|Append)Literal(?:ToBuffer)?\s*\(\s*\"((?:\\.|[^\"\\])*)\"",
                helper_body,
            ):
                literal = match.group(1)
                self.assertNotIn("@", literal, f"{path}: literal adapter received a token")
                self.assertTrue(literal.isascii(), f"{path}: literal adapter received non-ASCII text")

            self.assertIn("TryFormatUtf8LiteralToBuffer", source)
            self.assertIn("TryAppendUtf8LiteralToBuffer", source)
            self.assertIn("TryFormatUtf8TokensToBuffer", source)
            self.assertIn("TryAppendUtf8TokensToBuffer", source)


if __name__ == "__main__":
    unittest.main()
