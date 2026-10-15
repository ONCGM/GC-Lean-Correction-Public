#include "input_editor.h"
#include <wx/stc/stc.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/button.h>
InputEditor::InputEditor(wxWindow* parent,const std::string& contents,std::size_t line)
    :wxDialog(parent,wxID_ANY,"Edit input G-code",wxDefaultPosition,wxSize(850,650),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER){
    auto* layout=new wxBoxSizer(wxVERTICAL);
    layout->Add(new wxStaticText(this,wxID_ANY,"Save back replaces this input and keeps a .before-edit.N.bak backup. Recalculate after saving."),0,wxALL,10);
    editor_=new wxStyledTextCtrl(this,wxID_ANY);
    editor_->SetCodePage(wxSTC_CP_UTF8);
    editor_->StyleSetFont(wxSTC_STYLE_DEFAULT,wxFontInfo(10).Family(wxFONTFAMILY_TELETYPE));editor_->StyleClearAll();
    editor_->SetMarginType(0,wxSTC_MARGIN_NUMBER);editor_->SetMarginWidth(0,65);
    editor_->SetText(wxString::FromUTF8(contents));
    editor_->SetEOLMode(contents.find("\r\n")!=std::string::npos?wxSTC_EOL_CRLF:contents.find('\r')!=std::string::npos?wxSTC_EOL_CR:wxSTC_EOL_LF);
    editor_->EmptyUndoBuffer();editor_->GotoLine(static_cast<int>(line?line-1:0));
    layout->Add(editor_,1,wxEXPAND|wxLEFT|wxRIGHT,10);
    auto* buttons=new wxStdDialogButtonSizer;
    buttons->AddButton(new wxButton(this,wxID_OK,"Save back"));buttons->AddButton(new wxButton(this,wxID_CANCEL,"Cancel"));buttons->Realize();
    auto* discard=new wxButton(this,wxID_ANY,"Discard retained draft");
    discard->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){EndModal(wxID_REVERT);});
    layout->Add(discard,0,wxLEFT|wxTOP,10);
    layout->Add(buttons,0,wxALL|wxALIGN_RIGHT,10);SetSizer(layout);CentreOnParent();
}
std::string InputEditor::contents() const{return editor_->GetText().ToStdString(wxConvUTF8);}
