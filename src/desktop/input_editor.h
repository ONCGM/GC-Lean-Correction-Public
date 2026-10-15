#pragma once
#include <wx/dialog.h>
#include <string>
class wxStyledTextCtrl;
class InputEditor final:public wxDialog {
public:
    InputEditor(wxWindow*,const std::string&,std::size_t line);
    std::string contents() const;
private:
    wxStyledTextCtrl* editor_{};
};
