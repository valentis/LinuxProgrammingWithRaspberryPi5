#ifndef CALCULATOR_H
#define CALCULATOR_H

#include <QWidget>

class QLCDNumber;

class Calculator : public QWidget {
    Q_OBJECT
    public:
        Calculator(QWidget *parent = nullptr);
        private slots:
            void onButtonClicked( );
    private:
        void calculate( );
        QLCDNumber *lcd;
        double currentValue;
        QString pendingOperation;
};

#endif // CALCULATOR_H
