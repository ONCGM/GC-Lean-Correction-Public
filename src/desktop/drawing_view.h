#pragma once
#include "drawing.h"
#include <wx/panel.h>
class DrawingView final : public wxPanel {
public:
    explicit DrawingView(wxWindow* parent);
    void show(lean::drawing::Plot before, lean::drawing::Plot after = {});
private:
    lean::drawing::Plot before_,after_;
    void paint(wxPaintEvent&);
};
