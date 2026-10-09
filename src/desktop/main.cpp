#include <wx/app.h>
#include <wx/frame.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

class LeanCorrectionApp final : public wxApp
{
public:
    bool OnInit() override
    {
        // Top-level windows live beyond this function. wxWidgets destroys the
        // frame when it closes, then exits when the last top-level window closes.
        auto* window = new wxFrame(nullptr, wxID_ANY, "GC Lean Correction");

        // Each parent owns its child controls. SetSizer transfers ownership of
        // the layout to the panel; none of these objects needs a manual delete.
        auto* panel = new wxPanel(window);
        auto* message = new wxStaticText(panel, wxID_ANY,
            "GC Lean Correction\nDesktop starter", wxDefaultPosition,
            wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
        auto* layout = new wxBoxSizer(wxVERTICAL);
        layout->AddStretchSpacer();
        layout->Add(message, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, 20);
        layout->AddStretchSpacer();
        panel->SetSizer(layout);

        window->SetClientSize(window->FromDIP(wxSize(640, 360)));
        window->Centre();
        window->Show();
        return true;
    }
};

// Supplies the platform entry point and runs wxWidgets' mouse/keyboard event loop.
wxIMPLEMENT_APP(LeanCorrectionApp);
