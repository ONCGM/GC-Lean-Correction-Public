#include "code_view.h"

#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/stc/stc.h>
#include <algorithm>

CodeView::CodeView(wxWindow* parent, const wxString& name, bool diff)
    : wxPanel(parent), diff_(diff)
{
    auto* layout = new wxBoxSizer(wxVERTICAL);
    editor_ = new wxStyledTextCtrl(this, wxID_ANY);
    editor_->SetName(name);
    editor_->SetCodePage(wxSTC_CP_UTF8);
    editor_->StyleSetFont(wxSTC_STYLE_DEFAULT, wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE).FaceName("Consolas"));
    editor_->StyleClearAll();
    editor_->StyleSetForeground(wxSTC_STYLE_LINENUMBER, wxColour(100, 110, 120));
    editor_->StyleSetBackground(wxSTC_STYLE_LINENUMBER, wxColour(240, 243, 246));
    editor_->StyleSetBackground(1, wxColour(255, 230, 230));
    editor_->StyleSetForeground(1, wxColour(140, 30, 30));
    editor_->StyleSetEOLFilled(1, true);
    editor_->StyleSetBackground(2, wxColour(224, 245, 229));
    editor_->StyleSetForeground(2, wxColour(20, 100, 45));
    editor_->StyleSetEOLFilled(2, true);
    editor_->SetMarginType(0, wxSTC_MARGIN_RTEXT);
    editor_->SetMarginWidth(0, FromDIP(54));
    editor_->SetMarginWidth(1, 0);
    editor_->SetWrapMode(wxSTC_WRAP_NONE);
    editor_->SetScrollWidth(1);
    editor_->SetScrollWidthTracking(true);
    editor_->SetReadOnly(true);
    editor_->SetUseHorizontalScrollBar(true);
    editor_->SetToolTip(diff ? "Changed lines only. - is input, + is output. Gutter numbers refer to file lines."
                             : "Read-only G-code. Gutter numbers refer to file lines.");
    layout->Add(editor_, 1, wxEXPAND);
    note_ = new wxStaticText(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
    note_->SetMinSize(wxSize(0, -1));
    layout->Add(note_, 0, wxEXPAND | wxTOP | wxBOTTOM, FromDIP(4));
    SetSizer(layout);
    SetMinSize(wxSize(0, 0));
    clear();
    editor_->Bind(wxEVT_STC_UPDATEUI, [this](wxStyledTextEvent& event) {
        event.Skip();
        if (changing_view_) return;
        const bool vertical = editor_->GetFirstVisibleLine() != last_top_;
        const bool horizontal = editor_->GetXOffset() != last_horizontal_;
        remember_scroll();
        if ((vertical || horizontal) && on_scroll) on_scroll(vertical, horizontal);
    });
}

void CodeView::clear()
{
    set_document({});
    note_->SetLabel(diff_ ? "Calculate to compare." : "No code loaded.");
}

void CodeView::set_document(lean::preview::Document document)
{
    document_ = std::move(document);
    changing_view_ = true;
    editor_->Freeze();
    editor_->SetReadOnly(false);
    editor_->SetText(wxString::FromUTF8(document_.text.data(), document_.text.size()));
    editor_->MarginTextClearAll();
    for (std::size_t i = 0; i < document_.rows.size(); ++i) {
        const auto& row = document_.rows[i];
        const auto index = static_cast<int>(i);
        editor_->MarginSetText(index, std::to_string(row.line));
        editor_->MarginSetStyle(index, wxSTC_STYLE_LINENUMBER);
        if (row.kind != lean::preview::Kind::context) {
            editor_->StartStyling(editor_->PositionFromLine(index));
            editor_->SetStyling(editor_->LineLength(index), row.kind == lean::preview::Kind::removed ? 1 : 2);
        }
    }
    editor_->EmptyUndoBuffer();
    editor_->SetReadOnly(true);
    editor_->GotoPos(0);
    editor_->Thaw();
    remember_scroll();
    changing_view_ = false;
    wxString note = document_.shortened ? "Preview shortened; export keeps all lines."
        : (diff_ ? (document_.rows.empty() ? "No changed lines." : "- Input   + Output | file line numbers")
                 : "File line numbers | read-only");
    note_->SetLabel(note);
    note_->SetToolTip(note);
    Layout();
}

bool CodeView::show_line(std::size_t line)
{
    const auto found = std::find_if(document_.rows.begin(), document_.rows.end(),
        [&](const auto& row) { return row.line == line && (!diff_ || row.kind==lean::preview::Kind::added); });
    if (found == document_.rows.end() || found->line != line) return false;
    changing_view_ = true;
    const auto index = static_cast<int>(found - document_.rows.begin());
    editor_->GotoLine(index);
    editor_->SetSelection(editor_->PositionFromLine(index), editor_->GetLineEndPosition(index));
    editor_->SetFirstVisibleLine(std::max(0, index - 3));
    remember_scroll();
    changing_view_ = false;
    return true;
}

void CodeView::remember_scroll()
{
    last_top_ = editor_->GetFirstVisibleLine();
    last_horizontal_ = editor_->GetXOffset();
}

std::size_t CodeView::first_file_line() const
{
    if (document_.rows.empty()) return 1;
    const auto index = static_cast<std::size_t>(std::max(0,
        editor_->DocLineFromVisible(editor_->GetFirstVisibleLine())));
    const auto& row=document_.rows[std::min(index, document_.rows.size() - 1)];
    return row.source_line?row.source_line:row.line;
}

int CodeView::horizontal_offset() const { return editor_->GetXOffset(); }

void CodeView::sync_scroll(std::size_t line, int horizontal, bool vertical_changed, bool horizontal_changed)
{
    changing_view_ = true;
    if (vertical_changed) {
        if (const auto row = lean::preview::row_for_line(document_, line))
            editor_->SetFirstVisibleLine(editor_->VisibleFromDocLine(static_cast<int>(*row)));
    }
    if (horizontal_changed) editor_->SetXOffset(horizontal);
    // Scintilla may deliver UPDATEUI later: remember the actual, possibly
    // clamped position as well as suppressing immediate reentrant events.
    remember_scroll();
    changing_view_ = false;
}
