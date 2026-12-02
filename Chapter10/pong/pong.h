#ifndef PONGGAME_H // 헤더 파일 중복 포함 방지
#define PONGGAME_H

#include <QWidget> // Qt 위젯 클래스

// PongGame 클래스 선언: QWidget을 상속받아 사용자 정의 위젯 생성
class PongGame : public QWidget {
    Q_OBJECT // Qt의 시그널/슬롯 메커니즘 사용을 위한 매크로
    public:
        explicit PongGame(QWidget *parent = nullptr); // 생성자: 부모 위젯을 인자로 받음

    protected:
        void paintEvent(QPaintEvent *event) override; // 화면에 그림을 그리는 이벤트 핸들러 (재정의)
        void keyPressEvent(QKeyEvent *event) override; // 키보드 입력 이벤트를 처리하는 이벤트 핸들러
        void timerEvent(QTimerEvent *event) override; // 타이머 이벤트를 처리하는 이벤트 핸들러

    private:
        void updateGameLogic( ); // 게임 로직 업데이트 함수
        void resetEnemy( ); // 공의 위치 초기화 함수
        QRect m_player; // 플레이어 사각형 (위치와 크기 정보 저장)
        QRect m_enemy; // 공의 영역(위치와 크기 정보 저장)
        int m_score; // 점수
        int m_timerId; // 게임 루프 타이머 ID (타이머 식별자)
        int dx, dy; // 공의 이동 방향 (x, y축 이동량)
};

#endif // PONGGAME_H
