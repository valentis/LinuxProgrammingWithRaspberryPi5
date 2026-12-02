#include "pong.h" // PongGame 클래스 헤더 파일 포함

#include <QApplication> // Qt 애플리케이션 클래스 헤더 파일 포함

int main(int argc, char *argv[ ])
{
    QApplication a(argc, argv); // Qt 애플리케이션 객체 생성

    PongGame game; // PongGame 위젯 객체 생성
    game.resize(400, 300); // 위젯 크기를 400x300 픽셀로 설정
    game.setWindowTitle("Qt Pong Game"); // 타이틀바에 "Qt Pong Game" 표시
    game.show( ); // 위젯을 화면에 표시

    return a.exec( ); // Qt 이벤트 루프 시작 및 애플리케이션 실행
}
