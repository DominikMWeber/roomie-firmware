from roomie_assistant.ui.canvas import parse_markup, wrap_tokens


def text(lines):
    return ["".join(ch for ch, _ in line) for line in lines]


def test_wrap_keeps_runs_of_spaces_for_alignment():
    assert text(wrap_tokens(parse_markup("Anruf:   **in**"), 40)) == ["Anruf:   in"]


def test_wrap_drops_spaces_at_a_line_break():
    assert text(wrap_tokens(parse_markup("eins   zwei"), 6)) == ["eins", "zwei"]
