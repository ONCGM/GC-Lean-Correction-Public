#pragma once
#include "core/correction.h"
#include <wx/dialog.h>
#include <array>
class wxPanel;
class wxChoice;
class wxTextCtrl;
class wxSpinCtrl;
class wxCheckBox;
class wxStaticText;
class GridDialog final : public wxDialog
{
  public:
    GridDialog(wxWindow *parent, const lean::Settings &settings);
    lean::Grid grid() const
    {
        return grid_;
    }
    bool subdivide() const;
    double segment_length() const;
    double z_error() const;

  private:
    lean::Grid grid_;
    std::vector<lean::Grid> undo_;
    std::size_t selected_{};
    double base_{};
    bool bounds_dirty_{};
    wxPanel *canvas_{};
    wxChoice *point_{};
    wxSpinCtrl *rows_{}, *columns_{};
    wxCheckBox *pinned_{}, *subdivide_{};
    std::array<wxTextCtrl *, 5> values_{};
    std::array<wxTextCtrl *, 4> bounds_{};
    wxTextCtrl *length_{}, *error_{};
    wxStaticText *status_{}, *details_{};
    void refresh();
    void select(std::size_t index);
    void apply_point(bool confirm);
    void apply_layout();
    void commit(lean::Grid candidate);
    void paint();
};
