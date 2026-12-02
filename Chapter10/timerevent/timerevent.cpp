#include <QApplication>
#include <QLabel>
#include <QTimerEvent>

class Widget : public QLabel
{
    public:
        Widget( ) {
            timerId = startTimer(1000); // 1초마다 타이머 이벤트 발생
            resize(120, 35); // 위젯의 크기를 설정
        }

    protected:
        // 이벤트 처리를 위한 핸들러
        void timerEvent(QTimerEvent *event) override {
            if (event->timerId( ) == timerId) // 타이머의 ID가 동일하면
                setText(QString::number(cnt++)); // 증가된 값을 레이블에 표시
        }

    private:
        int timerId; // 타이머 ID를 저장하는 멤버 변수
        int cnt = 0; // 증가 표시를 위해 값을 저장하는 멤버 변수
};

int main(int argc, char *argv[ ])
{
    QApplication app(argc, argv);

    Widget widget;
    widget.show( );

    return app.exec( );
}
