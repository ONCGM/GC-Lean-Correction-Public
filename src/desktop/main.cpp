#include <wx/app.h>
#include "main_frame.h"

class LeanCorrectionApp final : public wxApp
{
public:
    bool OnInit() override
    {
        SetAppName("GCLeanCorrection");
        // wxWidgets owns the top-level frame and its child controls.
        auto* window = new MainFrame;
        window->Show();
        return true;
    }
};

// Supplies the platform entry point and runs wxWidgets' mouse/keyboard event loop.
wxIMPLEMENT_APP(LeanCorrectionApp);
