#include "MyCanvas.h"

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    MyCanvas* canvas = new MyCanvas();
    canvas->create(400, 400, "C++ Coding Challenge");
    glutMainLoop();
    return 0;
}
