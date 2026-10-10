#pragma once

#include "preview.h"
#include <wx/panel.h>
#include <functional>

class wxStyledTextCtrl;
class wxStaticText;

class CodeView final : public wxPanel {
public:
    CodeView(wxWindow* parent, const wxString& name, bool diff = false);
    void set_document(lean::preview::Document document);
    void clear();
    bool show_line(std::size_t line);
    std::size_t first_file_line() const;
    int horizontal_offset() const;
    void sync_scroll(std::size_t line, int horizontal, bool vertical_changed, bool horizontal_changed);
    // Called only for a new view position, never in response to sync_scroll.
    std::function<void(bool vertical_changed, bool horizontal_changed)> on_scroll;
private:
    wxStyledTextCtrl* editor_{};
    wxStaticText* note_{};
    lean::preview::Document document_;
    bool diff_{};
    bool changing_view_{};
    int last_top_{}, last_horizontal_{};
    void remember_scroll();
};
