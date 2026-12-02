#include "calculator.h"

#include <QApplication>

int main(int argc, char *argv[ ])
{
    QApplication a(argc, argv);

    Calculator calculator;
    calculator.setWindowTitle("Simple Calculator");
    calculator.resize(240, 240);
    calculator.show( );

    return a.exec( );
}
