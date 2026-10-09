#include <QApplication>
#include <QLabel>

int main(int argc, char* argv[])
{
    // Qt's application object must outlive the widgets it manages.
    QApplication application(argc, argv);

    // Both objects have automatic lifetimes: no manual new/delete is needed.
    QLabel window("GC Lean Correction\nDesktop starter");
    window.setWindowTitle("GC Lean Correction");
    window.setAlignment(Qt::AlignCenter);
    window.resize(640, 360);
    window.show();

    // Process mouse, keyboard, and window events until the last window closes.
    return application.exec();
}
