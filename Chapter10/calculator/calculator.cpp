#include "calculator.h"

#include <QVBoxLayout>
#include <QGridLayout>
#include <QPushButton>
#include <QLCDNumber>
#include <QMessageBox>

Calculator::Calculator(QWidget *parent) :
    QWidget(parent), currentValue(0), pendingOperation("") // 멤버 변수의 열거형 초기화
{
    // QLCDNumber 설정
    lcd = new QLCDNumber(this);
    lcd->setDigitCount(16); // 최대 10자리 숫자 표시
    lcd->setMaximumHeight(30); // 위젯의 최대 높이 지정

    // 버튼 생성
    QPushButton *buttons[16];
    QString buttonLabels[16] = { // 계산기 버튼에 표시될 문자열을 배열로 지정
        "7", "8", "9", "/",
        "4", "5", "6", "*",
        "1", "2", "3", "-",
        "0", "C", "=", "+"
    };

    // 그리드 레이아웃 설정
    QGridLayout *gridLayout = new QGridLayout;
    for (int i = 0; i < 16; ++i) {
        buttons[i] = new QPushButton(buttonLabels[i], this);
        gridLayout->addWidget(buttons[i], i / 4, i % 4); // 4x4 그리드에 배치
        connect(buttons[i], &QPushButton::clicked, this, &Calculator::onButtonClicked);
    }

    // 메인 레이아웃(QVBoxLayout) 설정
    QVBoxLayout *mainLayout = new QVBoxLayout;
    mainLayout->addWidget(lcd);
    mainLayout->addLayout(gridLayout); // 레이아웃에 레이아웃 추가
    setLayout(mainLayout);
}

void Calculator::onButtonClicked( )
{
    QPushButton *button = qobject_cast<QPushButton*>(sender( )); // 슬롯을 호출한 객체
    QString buttonText = button->text( ); // 현재 버튼의 문자

    if (buttonText >= "0" && buttonText <= "9") { // 숫자 버튼의 처리
        if (lcd->value( ) == 0) { // 처음 입력시 처리(표시된 숫자는 0)
            lcd->display(buttonText.toInt( ));
        } else { // 기존에 숫잣값이 있을 때의 처리
            QString currentValue = QString::number(lcd->value( ));
            currentValue += buttonText; // 기존 문자열 + 버튼의 문자열
            lcd->display(currentValue.toInt( )); // 처리된 숫자(문자열) 표시
        }
    } else if (buttonText == "C") { // Clear 버튼의 처리
        lcd->display(0);
    } else if (buttonText == "=") { // 계산 수행의 처리
        calculate( ); // 계산을 위한 calculate( ) 메서드 호출
    } else { // 연산자 버튼의 처리
        if (!pendingOperation.isEmpty( )) { // 이전 연산자가 대기 중인지 확인
            calculate( ); // 계산을 위한 calculate( ) 메서드 호출
        }
        currentValue = lcd->value( ); // 다음 계산을 위해 현재의 값을 멤버 변수에 저장
        pendingOperation = buttonText; // 다음 계산을 위해 연산자를 멤버 변수에 저장
        lcd->display(0); // QLCDNumber 위젯에 0을 표시
    }
}

void Calculator::calculate( )
{
    double result = currentValue;
    double newValue = lcd->value( );

    if (pendingOperation == "+") {
        result += newValue;
    } else if (pendingOperation == "-") {
        result -= newValue;
    } else if (pendingOperation == "*") {
        result *= newValue;
    } else if (pendingOperation == "/") {
        if (newValue != 0) {
            result /= newValue;
        } else {
            lcd->display("Error");
            QMessageBox::warning(this, "Calculator", "Error : Divided by zero");
            return;
        }
    }

    lcd->display(result);
    pendingOperation = "";
}
