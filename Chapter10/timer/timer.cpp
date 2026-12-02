#include <QApplication>
#include <QLabel>
#include <QTimer>

int main(int argc, char *argv[ ])
{
    QApplication a(argc, argv);
    QLabel label;
    QTimer timer;
    int cnt = 0;

    // timer 객체의 timeout( ) 시그널과 람다 함수를 연결
    QObject::connect(&timer, &QTimer::timeout, [&]{label.setText(QString::number(cnt++));});
    timer.start(1000); // 1초마다 타이머 발생
    label.resize(120, 35);
    label.show( );

    return a.exec( );
}
