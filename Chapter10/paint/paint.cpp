#include <QApplication>     // Qt 애플리케이션 클래스
#include <QWidget>          // 기본 위젯 클래스
#include <QPainter>         // 2D 그래픽스 작업을 위한 클래스

class Widget : public QWidget   // 사용자 정의 위젯 클래스
{
    protected:
        // 위젯에 그림을 그리는 이벤트 핸들러
        void paintEvent(QPaintEvent *event) override {
            Q_UNUSED(event);            // 사용하지 않는 파라미터에 대한 컴파일러 경고를 제거
            QPainter painter(this);     // QPainter 객체 생성, 그림을 그릴 대상으로 현재 위젯(this) 지정
            painter.setPen(Qt::blue);   // 펜 색상을 파란색으로 설정
            painter.setFont(QFont("Arial", 30));    // 폰트를 Arial, 크기 30으로 설정

            // 위젯 중앙에 "Hello, Qt!" 문자열 표ㅛ시
            painter.drawText(rect( ), Qt::AlignCenter, "Hello, Qt!");
            painter.drawEllipse(50, 50, 100, 100);  // 좌표 (50, 50)을기 준으로 폭 100, 높이 100인 원 그림
        }
};

int main(int argc, char *argv[ ])
{
    QApplication app(argc, argv);   // Qt 애플리케이션 객체 생성

    Widget widget;                  // 사용자 정의 위젯 객체 생성
    widget.resize(300, 200);        // 위젯 크기를 300x200으로 설정
    widget.show( );                 // 위젯을 화면에 표시

    return app.exec( ); // Qt 이벤트 루프 시작 (애플리케이션 실행)
}
