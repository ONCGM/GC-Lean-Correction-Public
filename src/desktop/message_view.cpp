#include "message_view.h"
#include "preview.h"
#include <algorithm>
MessageView::MessageView(wxWindow *parent) : wxStyledTextCtrl(parent, wxID_ANY)
{
    SetCodePage(wxSTC_CP_UTF8);
    StyleSetFont(wxSTC_STYLE_DEFAULT, wxFontInfo(10));
    StyleClearAll();
    for (int i = 0; i < 5; ++i)
        SetMarginWidth(i, 0);
    SetWrapMode(wxSTC_WRAP_WORD);
    SetUseHorizontalScrollBar(false);
    SetReadOnly(true);
    StyleSetForeground(1, wxColour(0, 90, 180));
    StyleSetUnderline(1, true);
    StyleSetHotSpot(1, true);
    StyleSetForeground(2, wxColour(160, 90, 0));
    StyleSetBold(2, true);
    StyleSetForeground(3, wxColour(170, 25, 25));
    StyleSetBold(3, true);
    SetHotspotActiveUnderline(true);
    SetName("Messages: line, severity, description");
    SetToolTip("Click a source-line link to inspect the code. With keyboard focus, move to a "
               "message and press Enter. Text can be selected and copied.");
    Bind(wxEVT_STC_HOTSPOT_CLICK, [this](wxStyledTextEvent &e) {
        int row = LineFromPosition(e.GetPosition());
        if (row >= 0 && static_cast<std::size_t>(row) < links_.size() && links_[row] && on_line)
            on_line(links_[row]);
    });
    Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &e) {
        if (e.GetKeyCode() == WXK_RETURN || e.GetKeyCode() == WXK_NUMPAD_ENTER)
        {
            int row = LineFromPosition(GetCurrentPos());
            if (row >= 0 && static_cast<std::size_t>(row) < links_.size() && links_[row] && on_line)
            {
                on_line(links_[row]);
                return;
            }
        }
        e.Skip();
    });
}
void MessageView::ChangeValue(const wxString &text)
{
    SetReadOnly(false);
    SetText(text);
    SetReadOnly(true);
    links_.clear();
    GotoPos(0);
}
void MessageView::set_result(const lean::Result &r, const std::string &details)
{
    const auto model = lean::preview::diagnostic_rows(r);
    struct Style
    {
        int start, length, style;
    };
    std::vector<Style> styles;
    std::string output;
    std::vector<std::size_t> links;
    for (const auto &m : model.messages)
    {
        std::string description = m.description;
        std::replace(description.begin(), description.end(), '\n', ' ');
        std::replace(description.begin(), description.end(), '\r', ' ');
        const std::string label = m.line ? "Line " + std::to_string(m.line) : "Job";
        const std::string severity = lean::preview::severity_name(m.severity);
        const auto entry = label + " | " + severity + " | " + description + "\n";
        if (output.size() + entry.size() > lean::preview::byte_limit ||
            links.size() >= lean::preview::row_limit)
        {
            output += "More messages are available in the report and Changes.\n";
            break;
        }
        if (m.line)
            styles.push_back({static_cast<int>(output.size()), static_cast<int>(label.size()), 1});
        if (m.severity != lean::preview::Severity::note)
            styles.push_back({static_cast<int>(output.size() + label.size() + 3),
                              static_cast<int>(severity.size()),
                              m.severity == lean::preview::Severity::error ? 3 : 2});
        output += entry;
        links.push_back(m.line);
    }
    if (output.size() + details.size() < lean::preview::byte_limit)
        output += "\n" + details;
    ChangeValue(wxString::FromUTF8(output));
    links_ = std::move(links);
    for (auto s : styles)
    {
        StartStyling(s.start);
        SetStyling(s.length, s.style);
    }
}
bool MessageView::show_source_line(std::size_t line)
{
    const auto it = std::find(links_.begin(), links_.end(), line);
    if (it == links_.end())
        return false;
    const int row = static_cast<int>(it - links_.begin());
    GotoLine(row);
    SetSelection(PositionFromLine(row), GetLineEndPosition(row));
    EnsureCaretVisible();
    return true;
}
