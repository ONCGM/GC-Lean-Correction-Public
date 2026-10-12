#include "grid_dialog.h"
#include "io/profiles.h"
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dcbuffer.h>
#include <wx/display.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
namespace
{
wxString num(double x)
{
    return wxString::FromUTF8(lean::profiles::decimal(x));
}
double read(wxTextCtrl *c)
{
    double v{};
    if (!c->GetValue().ToCDouble(&v) || !std::isfinite(v) || std::abs(v) > 1e9)
        throw std::runtime_error(
            "Enter finite numbers using a decimal dot (maximum magnitude 1e9).");
    return v;
}
struct View
{
    double xmin, xmax, ymin, ymax, scale, ox, oy;
    wxPoint at(double x, double y) const
    {
        return {static_cast<int>(std::lround(ox + (x - xmin) * scale)),
                static_cast<int>(std::lround(oy - (y - ymin) * scale))};
    }
};
View view(const lean::Grid &g, wxSize size)
{
    double x0 = g.xmin, x1 = g.xmax, y0 = g.ymin, y1 = g.ymax;
    for (const auto &t : lean::grid_triangles(g))
        for (const auto &p : {t.a, t.b, t.c})
        {
            x0 = std::min(x0, p.x);
            x1 = std::max(x1, p.x);
            y0 = std::min(y0, p.y);
            y1 = std::max(y1, p.y);
        }
    const double scale =
        std::max(1e-300, std::min((size.x - 60) / (x1 - x0), (size.y - 60) / (y1 - y0)));
    return {x0, x1, y0, y1, scale, 30.0, static_cast<double>(size.y - 30)};
}
} // namespace
GridDialog::GridDialog(wxWindow *parent, const lean::Settings &settings)
    : wxDialog(parent, wxID_ANY, "Calibration grid", wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      grid_(settings.grid), base_(settings.override_down.value_or(settings.drawing_z_max))
{
    auto *outer = new wxBoxSizer(wxVERTICAL);
    auto *scroll = new wxScrolledWindow(this);
    scroll->SetScrollRate(12, 12);
    auto *body = new wxBoxSizer(wxVERTICAL);
    auto *top = new wxBoxSizer(wxHORIZONTAL);
    rows_ = new wxSpinCtrl(scroll, wxID_ANY);
    columns_ = new wxSpinCtrl(scroll, wxID_ANY);
    rows_->SetRange(2, 16);
    columns_->SetRange(2, 16);
    top->Add(new wxStaticText(scroll, wxID_ANY, "Rows"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    top->Add(rows_, 0, wxALL, 5);
    top->Add(new wxStaticText(scroll, wxID_ANY, "Columns"), 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    top->Add(columns_, 0, wxALL, 5);
    auto *resize = new wxButton(scroll, wxID_ANY, "Resize / recover");
    top->Add(resize, 0, wxALL, 5);
    pinned_ = new wxCheckBox(scroll, wxID_ANY, "Pin boundaries");
    top->Add(pinned_, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);
    body->Add(top, 0, wxEXPAND);
    auto *scope = new wxBoxSizer(wxHORIZONTAL);
    int b = 0;
    for (const auto *label : {"X min", "X max", "Y min", "Y max"})
    {
        scope->Add(new wxStaticText(scroll, wxID_ANY, label), 0, wxALL | wxALIGN_CENTER_VERTICAL,
                   4);
        bounds_[b] = new wxTextCtrl(scroll, wxID_ANY, "", wxDefaultPosition, wxSize(90, -1));
        bounds_[b]->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { bounds_dirty_ = true; });
        scope->Add(bounds_[b++], 0, wxALL, 4);
    }
    auto *resetBounds = new wxButton(scroll, wxID_ANY, "Set bounds");
    scope->Add(resetBounds, 0, wxALL, 4);
    body->Add(scope, 0, wxEXPAND);
    auto *middle = new wxBoxSizer(wxHORIZONTAL);
    canvas_ = new wxPanel(scroll, wxID_ANY, wxDefaultPosition, wxSize(480, 350));
    canvas_->SetMinSize(wxSize(350, 300));
    canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);
    middle->Add(canvas_, 1, wxEXPAND | wxALL, 6);
    auto *inspector = new wxBoxSizer(wxVERTICAL);
    point_ = new wxChoice(scroll, wxID_ANY);
    inspector->Add(point_, 0, wxEXPAND | wxALL, 4);
    details_ = new wxStaticText(scroll, wxID_ANY, "");
    inspector->Add(details_, 0, wxEXPAND | wxALL, 4);
    auto *fields = new wxFlexGridSizer(2, 5, 5);
    int index = 0;
    for (const auto *label : {"Actual X", "Actual Y", "X shift", "Y shift", "Z offset"})
    {
        fields->Add(new wxStaticText(scroll, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
        values_[index] = new wxTextCtrl(scroll, wxID_ANY, "", wxDefaultPosition, wxSize(140, -1));
        fields->Add(values_[index++], 1, wxEXPAND);
    }
    inspector->Add(fields, 0, wxALL, 4);
    const auto action = [&](const char *title, std::function<void()> fn) {
        auto *button = new wxButton(scroll, wxID_ANY, title);
        inspector->Add(button, 0, wxEXPAND | wxALL, 3);
        button->Bind(wxEVT_BUTTON, [this, fn](wxCommandEvent &) {
            try
            {
                fn();
            }
            catch (const std::exception &e)
            {
                wxMessageBox(wxString::FromUTF8(e.what()), "Grid edit", wxOK | wxICON_ERROR, this);
            }
        });
    };
    action("Apply / confirm point", [this] {
        apply_point(true);
        refresh();
    });
    action("Average neighbors", [this] {
        apply_point(false);
        auto g = grid_;
        lean::average_point(g, selected_);
        commit(std::move(g));
    });
    action("Reset point", [this] {
        auto g = grid_;
        auto &p = g.points[selected_];
        p.x = p.nominal_x;
        p.y = p.nominal_y;
        p.z = 0;
        p.measured = false;
        p.confirmed = false;
        commit(std::move(g));
    });
    action("Reset all offsets and shifts", [this] {
        auto g = lean::make_grid(grid_.rows, grid_.columns, grid_.xmin, grid_.xmax, grid_.ymin,
                                 grid_.ymax);
        g.archived = grid_.archived;
        g.pinned = grid_.pinned;
        commit(std::move(g));
    });
    action("Undo grid edit", [this] {
        if (!undo_.empty())
        {
            bounds_dirty_ = false;
            grid_ = std::move(undo_.back());
            undo_.pop_back();
            refresh();
        }
    });
    middle->Add(inspector, 0, wxALL, 6);
    body->Add(middle, 1, wxEXPAND);
    status_ = new wxStaticText(scroll, wxID_ANY, "");
    body->Add(status_, 0, wxEXPAND | wxALL, 6);
    auto *subdivisions = new wxBoxSizer(wxHORIZONTAL);
    subdivide_ = new wxCheckBox(scroll, wxID_ANY, "Extra subdivisions");
    subdivide_->SetValue(settings.subdivide);
    subdivisions->Add(subdivide_, 0, wxALL, 5);
    subdivisions->Add(new wxStaticText(scroll, wxID_ANY, "Max length (mm)"), 0,
                      wxALL | wxALIGN_CENTER_VERTICAL, 5);
    length_ = new wxTextCtrl(scroll, wxID_ANY, num(settings.segment_length), wxDefaultPosition,
                             wxSize(100, -1));
    subdivisions->Add(length_, 0, wxALL, 5);
    subdivisions->Add(new wxStaticText(scroll, wxID_ANY, "Max Z error (mm)"), 0,
                      wxALL | wxALIGN_CENTER_VERTICAL, 5);
    error_ =
        new wxTextCtrl(scroll, wxID_ANY, num(settings.z_error), wxDefaultPosition, wxSize(100, -1));
    subdivisions->Add(error_, 0, wxALL, 5);
    body->Add(subdivisions, 0, wxEXPAND);
    auto *help = new wxStaticText(
        scroll, wxID_ANY,
        "Select a point on the grid or in the list. Confirm each corner. Gray dashed cells are "
        "derived support, outside the fixed scope.\nResize recovers archived points at matching "
        "nominal locations. Set bounds shares the area across all modes; new corners need confirmation.\n"
        "Coarser grids approximate the old surface. Undo keeps 32 "
        "edits.\nContinuous mode always splits at triangle boundaries. Extra subdivisions limit "
        "segment length; Z error is checked after rounding.");
    body->Add(help, 0, wxALL, 6);
    scroll->SetSizer(body);
    outer->Add(scroll, 1, wxEXPAND);
    outer->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
    SetSizer(outer);
    const auto displayIndex = wxDisplay::GetFromWindow(parent);
    const auto area =
        wxDisplay(displayIndex == wxNOT_FOUND ? 0 : static_cast<unsigned>(displayIndex))
            .GetClientArea();
    SetSize(std::min(1050, area.width * 9 / 10), std::min(820, area.height * 9 / 10));
    CentreOnParent();
    const auto guarded = [this](auto fn) {
        try
        {
            fn();
        }
        catch (const std::exception &e)
        {
            refresh();
            wxMessageBox(wxString::FromUTF8(e.what()), "Grid edit", wxOK | wxICON_ERROR, this);
        }
    };
    resize->Bind(wxEVT_BUTTON, [this, guarded](wxCommandEvent &) {
        guarded([&] { apply_layout(); });
    });
    resetBounds->Bind(wxEVT_BUTTON, [this, guarded](wxCommandEvent &) {
        guarded([&] { apply_layout(); });
    });
    pinned_->Bind(wxEVT_CHECKBOX, [this, guarded](wxCommandEvent &) {
        guarded([&] {
            const bool pin = pinned_->GetValue();
            apply_point(false);
            auto g = grid_;
            if (pin)
                lean::pin_grid(g);
            else
                g.pinned = false;
            commit(std::move(g));
        });
    });
    point_->Bind(wxEVT_CHOICE, [this, guarded](wxCommandEvent &e) {
        guarded([&] { select(static_cast<std::size_t>(e.GetSelection())); });
    });
    canvas_->Bind(wxEVT_PAINT, [this](wxPaintEvent &) { paint(); });
    canvas_->Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
        canvas_->Refresh();
        e.Skip();
    });
    canvas_->Bind(wxEVT_LEFT_DOWN, [this, guarded](wxMouseEvent &e) {
        const auto v = view(grid_, canvas_->GetClientSize());
        double distance = 225;
        auto chosen = selected_;
        for (std::size_t i = 0; i < grid_.points.size(); ++i)
        {
            auto p = v.at(grid_.points[i].x, grid_.points[i].y);
            double d = std::pow(p.x - e.GetX(), 2) + std::pow(p.y - e.GetY(), 2);
            if (d < distance)
            {
                distance = d;
                chosen = i;
            }
        }
        guarded([&] { select(chosen); });
    });
    // Actual coordinates and shifts are two views of the same edit.
    for (int i = 0; i < 4; ++i)
        values_[i]->Bind(wxEVT_TEXT, [this, i](wxCommandEvent &) {
            double x{};
            if (!values_[i]->GetValue().ToCDouble(&x) || !std::isfinite(x))
                return;
            const auto &p = grid_.points[selected_];
            const double n = i % 2 == 0 ? p.nominal_x : p.nominal_y;
            values_[i < 2 ? i + 2 : i - 2]->ChangeValue(num(i < 2 ? x - n : x + n));
        });
    Bind(
        wxEVT_BUTTON,
        [this, guarded](wxCommandEvent &) {
            guarded([&] {
                apply_layout();
                const double length = segment_length(), error = z_error();
                if (length < 1e-6 || error < 0.0001)
                    throw std::runtime_error(
                        "Max length must be at least 0.000001 mm; Z error at least 0.0001 mm.");
                EndModal(wxID_OK);
            });
        },
        wxID_OK);
    refresh();
}
bool GridDialog::subdivide() const
{
    return subdivide_->GetValue();
}
double GridDialog::segment_length() const
{
    return read(length_);
}
double GridDialog::z_error() const
{
    return read(error_);
}
void GridDialog::commit(lean::Grid candidate)
{
    lean::validate_grid(candidate);
    if (undo_.size() == 32)
        undo_.erase(undo_.begin());
    undo_.push_back(grid_);
    grid_ = std::move(candidate);
    refresh();
}
void GridDialog::apply_layout()
{
    // Capture pending controls before applying a point can refresh the inspector.
    const auto rows = rows_->GetValue(), columns = columns_->GetValue();
    const double xmin = read(bounds_[0]), xmax = read(bounds_[1]);
    const double ymin = read(bounds_[2]), ymax = read(bounds_[3]);
    lean::make_grid(rows, columns, xmin, xmax, ymin, ymax); // Validate before editing.
    apply_point(false);
    if (rows != static_cast<int>(grid_.rows) || columns != static_cast<int>(grid_.columns) ||
        xmin != grid_.xmin || xmax != grid_.xmax || ymin != grid_.ymin || ymax != grid_.ymax)
    {
        auto candidate = lean::resize_grid(grid_, rows, columns, xmin, xmax, ymin, ymax);
        bounds_dirty_ = false;
        commit(std::move(candidate));
    }
    else
    {
        bounds_dirty_ = false;
        refresh();
    }
}
void GridDialog::apply_point(bool confirm)
{
    auto g = grid_;
    auto &p = g.points[selected_];
    const double x = read(values_[0]), y = read(values_[1]), z = read(values_[4]);
    const bool changed = p.x != x || p.y != y || p.z != z;
    if (changed)
    {
        p.x = x;
        p.y = y;
        p.z = z;
        p.measured = true;
        p.confirmed = true;
    }
    if (confirm)
        p.confirmed = true;
    if (changed || p.confirmed != grid_.points[selected_].confirmed)
        commit(std::move(g));
}
void GridDialog::select(std::size_t i)
{
    apply_point(false);
    selected_ = i;
    refresh();
}
void GridDialog::refresh()
{
    selected_ = std::min(selected_, grid_.points.size() - 1);
    rows_->SetValue(static_cast<int>(grid_.rows));
    columns_->SetValue(static_cast<int>(grid_.columns));
    pinned_->SetValue(grid_.pinned);
    const double bounds[] = {grid_.xmin, grid_.xmax, grid_.ymin, grid_.ymax};
    if (!bounds_dirty_)
        for (int i = 0; i < 4; ++i)
            bounds_[i]->ChangeValue(num(bounds[i]));
    point_->Clear();
    for (std::size_t i = 0; i < grid_.points.size(); ++i)
        point_->Append(wxString::Format("Row %zu / Col %zu%s", i / grid_.columns + 1,
                                        i % grid_.columns + 1,
                                        grid_.points[i].confirmed ? " - confirmed" : ""));
    point_->SetSelection(static_cast<int>(selected_));
    const auto &p = grid_.points[selected_];
    const double vs[] = {p.x, p.y, p.x - p.nominal_x, p.y - p.nominal_y, p.z};
    for (int i = 0; i < 5; ++i)
        values_[i]->ChangeValue(num(vs[i]));
    details_->SetLabel("Nominal: " + num(p.nominal_x) + ", " + num(p.nominal_y) + "\n" +
                       (p.measured ? "Measured" : "Derived / initial") +
                       " | Reference Z: " + num(base_ + p.z));
    status_->SetLabel(
        wxString::Format("Corners: %s | Archived points: %zu | Undo: %zu",
                         lean::corners_confirmed(grid_) ? "all confirmed" : "confirmation required",
                         grid_.archived.size(), undo_.size()));
    canvas_->Refresh();
}
void GridDialog::paint()
{
    wxAutoBufferedPaintDC dc(canvas_);
    dc.SetBackground(wxBrush(wxColour(248, 250, 252)));
    dc.Clear();
    const auto v = view(grid_, canvas_->GetClientSize());
    for (const auto &t : lean::grid_triangles(grid_))
    {
        dc.SetPen(wxPen(t.helper ? wxColour(175, 180, 185) : wxColour(115, 130, 145), 1,
                        t.helper ? wxPENSTYLE_SHORT_DASH : wxPENSTYLE_SOLID));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        wxPoint points[] = {v.at(t.a.x, t.a.y), v.at(t.b.x, t.b.y), v.at(t.c.x, t.c.y)};
        dc.DrawPolygon(3, points);
    }
    dc.SetPen(wxPen(wxColour(35, 110, 190), 2));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    const auto lo = v.at(grid_.xmin, grid_.ymax), hi = v.at(grid_.xmax, grid_.ymin);
    dc.DrawRectangle(lo.x, lo.y, hi.x - lo.x, hi.y - lo.y);
    for (std::size_t i = 0; i < grid_.points.size(); ++i)
    {
        const auto &p = grid_.points[i];
        const auto at = v.at(p.x, p.y);
        dc.SetPen(*wxWHITE_PEN);
        dc.SetBrush(wxBrush(i == selected_ ? wxColour(235, 130, 40)
                            : p.confirmed  ? wxColour(40, 150, 95)
                                           : wxColour(60, 115, 185)));
        dc.DrawCircle(at, i == selected_ ? 7 : 5);
        if (grid_.points.size() <= 36)
            dc.DrawText(num(p.z), at.x + 7, at.y - 15);
    }
    dc.SetTextForeground(wxColour(45, 55, 65));
    dc.DrawText("XY measurement locations / Z offsets (mm)", 8, 6);
}
