#pragma once
#include "diagnostics.h"
#include <functional>
#include <wx/stc/stc.h>
class MessageView final : public wxStyledTextCtrl
{
    std::vector<std::size_t> links_;

  public:
    explicit MessageView(wxWindow *);
    void ChangeValue(const wxString &);
    void Clear()
    {
        ChangeValue({});
    }
    void set_result(const lean::preview::Diagnostics &, const std::string &details);
    bool show_source_line(std::size_t);
    std::function<void(std::size_t)> on_line;
};
