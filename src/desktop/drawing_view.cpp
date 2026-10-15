#include "drawing_view.h"
#include <wx/dcbuffer.h>
#include <algorithm>
#include <cmath>
DrawingView::DrawingView(wxWindow* parent):wxPanel(parent){
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT,&DrawingView::paint,this);
    Bind(wxEVT_SIZE,[this](wxSizeEvent& e){Refresh();e.Skip();});
    SetToolTip("Read-only comparison. Blue/green: drawing. Gray: travel or unclassified motion. Z uses source progress, not estimated machine time.");
}
void DrawingView::show(lean::drawing::Plot before,lean::drawing::Plot after){
    before_=std::move(before);after_=std::move(after);Refresh();
}
void DrawingView::paint(wxPaintEvent&){
    wxAutoBufferedPaintDC dc(this);dc.SetBackground(*wxWHITE_BRUSH);dc.Clear();
    const auto size=GetClientSize();if(size.x<180 || size.y<160)return;
    double xmin=0,xmax=1,ymin=0,ymax=1,zmin=0,zmax=1;
    bool xy=false,depth=false;
    for(const auto* p:{&before_,&after_}){
        if(p->xmin && p->ymin){
            if(!xy){xmin=*p->xmin;xmax=*p->xmax;ymin=*p->ymin;ymax=*p->ymax;xy=true;}
            else {xmin=std::min(xmin,*p->xmin);xmax=std::max(xmax,*p->xmax);ymin=std::min(ymin,*p->ymin);ymax=std::max(ymax,*p->ymax);}
        }
        if(p->zmin){if(!depth){zmin=*p->zmin;zmax=*p->zmax;depth=true;}else{zmin=std::min(zmin,*p->zmin);zmax=std::max(zmax,*p->zmax);}}
    }
    const double dx=std::max(1.0,xmax-xmin),dy=std::max(1.0,ymax-ymin);
    const wxColour colors[]={wxColour(35,105,195),wxColour(20,145,90)};
    const int half=size.x/2,top=32,height=std::max(30,size.y*55/100-45);
    for(int side=0;side<2;++side){
        const auto& p=side?after_:before_;
        const int left=side*half+40,width=half-55;
        dc.SetTextForeground(*wxBLACK);
        dc.DrawText(side?"AFTER":"BEFORE",side*half+10,8);
        const double scale=std::min(width/dx,height/dy);
        const double ox=left+(width-dx*scale)/2,oy=top+(height-dy*scale)/2;
        const auto px=[&](double x){return static_cast<int>(ox+(x-xmin)*scale);};
        const auto py=[&](double y){return static_cast<int>(oy+(ymax-y)*scale);};
        dc.SetPen(wxPen(wxColour(225,230,235)));
        for(int i=0;i<=5;++i){
            const int xx=px(xmin+dx*i/5),yy=py(ymax-dy*i/5);
            dc.DrawLine(xx,py(ymax),xx,py(ymax-dy));dc.DrawLine(px(xmin),yy,px(xmin+dx),yy);
        }
        dc.SetClippingRegion(left,top,width,height+1);
        for(const auto& s:p.segments){
            if(!s.xy_known)continue;
            dc.SetPen(wxPen(s.drawing?colors[side]:wxColour(185,190,195),s.drawing?2:1));
            dc.DrawLine(px(s.a.x),py(s.a.y),px(s.b.x),py(s.b.y));
        }
        dc.DestroyClippingRegion();
        dc.DrawText(wxString::Format("X %.2f .. %.2f mm",xmin,xmax),side*half+10,top+height+5);
        dc.DrawText(wxString::Format("Y %.2f .. %.2f mm",ymin,ymax),side*half+10,top+height+23);
        if(p.segments.empty())dc.DrawText(side?"Calculate for output":"No drawable path",left,top+10);
    }
    const int ztop=size.y*55/100+40,zbottom=std::max(ztop+15,size.y-60);
    const int zl=65,zr=size.x-20;
    dc.SetTextForeground(*wxBLACK);
    dc.DrawText(depth?wxString::Format("Z %.4f max",zmax):wxString("Z: unavailable"),5,ztop-22);
    dc.DrawText(wxString::Format("%.4f min",zmin),5,zbottom+3);
    dc.SetPen(wxPen(wxColour(220,225,230)));
    for(int i=0;i<=4;++i)dc.DrawLine(zl,ztop+(zbottom-ztop)*i/4,zr,ztop+(zbottom-ztop)*i/4);
    const double range=std::max(0.001,zmax-zmin);
    const auto zx=[&](double t){return zl+static_cast<int>((zr-zl)*t);};
    const auto zy=[&](double z){return zbottom-static_cast<int>((z-zmin)/range*(zbottom-ztop));};
    for(int side=0;side<2;++side){
        dc.SetPen(wxPen(colors[side],side?2:1));
        for(const auto& s:(side?after_:before_).segments)
            if(s.a.z && s.b.z)dc.DrawLine(zx(s.a.progress),zy(*s.a.z),zx(s.b.progress),zy(*s.b.z));
    }
    dc.DrawText("0%    Source progress (not seconds)    100% | Blue: before  Green: after",zl,zbottom+20);
    auto note=wxString::FromUTF8(before_.note+" "+after_.note);
    dc.DrawText(note,5,size.y-19);
}
