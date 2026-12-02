#include "pong.h" // PongGame 클래스 헤더 파일 포함

#include <QWidget> // Qt 위젯 클래스
#include <QPainter> // 2D 그래픽스 클래스
#include <QKeyEvent> // 키보드 이벤트 클래스
#include <QTimer> // 타이머 클래스
#include <QRandomGenerator> // 난수 생성 클래스

// PongGame 클래스 생성자
PongGame::PongGame(QWidget *parent)
    : QWidget(parent), // 부모 클래스 생성자 호출
    m_player(50, 50, 24, 24), // 플레이어 사각형 초기화(좌표: 50, 50, 크기: 24x24)
    m_enemy(200, 200, 20, 20), // 공의 영역 초기화(좌표: 200, 200, 크기: 20x20)
    m_score(0) // 점수 초기화
{
    dx = dy = 4; // 공의 초기 이동 방향 설정(x, y축 이동량)
    m_timerId = startTimer(16); // 16ms 간격으로 타이머 시작(60 FPS와 유사), 타이머 ID 저장
}

// timerEvent: 타이머 이벤트 핸들러
void PongGame::timerEvent(QTimerEvent *event)
{
    if (event->timerId( ) == m_timerId) { // 발생한 이벤트가 게임 루프 타이머인지 확인
        updateGameLogic( ); // 게임 로직 업데이트 함수 호출
        update( ); // 화면 갱신 함수 호출 (paintEvent 함수를 호출)
    }
}

// paintEvent: 화면에 그림을 그리는 이벤트 핸들러
void PongGame::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event); // 사용하지 않는 파라미터에 대한 경고 방지
    QPainter painter(this); // QPainter 객체 생성(그림을 그릴 대상: 현재 위젯)
    painter.setRenderHint(QPainter::Antialiasing); // 앤티앨리어싱 설정(선택 사항, 더 부드러운 그림)
    painter.fillRect(rect( ), Qt::white); // 배경을 흰색으로 채우기

    // 플레이어 (파란 사각형) 그리기
    painter.setBrush(Qt::blue); // 브러시 색상 설정(파란색)
    painter.drawRect(m_player); // 플레이어 사각형 그리기

    // 공 (빨간 원) 그리기
    painter.setBrush(Qt::red); // 브러시 색상 설정(빨간색)
    painter.drawEllipse(m_enemy); // 공을 위한 원 그리기

    // 점수 표시
    painter.setPen(Qt::black); // 펜 색상 설정(검은색)
    painter.drawText(10, 20, QString("Score: %1").arg(m_score)); // 점수를 화면에 표시
}

// keyPressEvent: 키보드 입력 이벤트 핸들러
void PongGame::keyPressEvent(QKeyEvent *event)
{
    switch (event->key( )) { // 눌린 키에 따라 분기
        case Qt::Key_Left: // 왼쪽 화살표 키
            m_player.translate(-10, 0); // 플레이어를 왼쪽으로 10픽셀 이동
            break;
        case Qt::Key_Right: // 오른쪽 화살표 키
            m_player.translate(10, 0); // 플레이어를 오른쪽으로 10픽셀 이동
            break;
        case Qt::Key_Up: // 위쪽 화살표 키
            m_player.translate(0, -10); // 플레이어를 위쪽으로 10픽셀 이동
            break;
        case Qt::Key_Down: // 아래쪽 화살표 키
            m_player.translate(0, 10); // 플레이어를 아래쪽으로 10픽셀 이동
            break;
    }

    // 플레이어가 게임 화면 경계를 벗어나지 않도록 처리
    if (m_player.left( ) < 0) m_player.moveLeft(0); // 왼쪽 경계
    if (m_player.right( ) > width( )) m_player.moveRight(width( )); // 오른쪽 경계
    if (m_player.top( ) < 0) m_player.moveTop(0); // 위쪽 경계
    if (m_player.bottom( ) > height( )) m_player.moveBottom(height( )); // 아래쪽 경계

    update( ); // 화면 갱신(paintEvent( ) 함수를 호출)
}

// updateGameLogic: 게임 로직 업데이트 함수
void PongGame::updateGameLogic( )
{
    // 공의이동
    m_enemy.translate(dx, dy); // 현재 방향(dx, dy)으로 공 이동

    // 경계 처리: 공이 게임 화면 경계를 벗어나면 방향을 반대로 바꾸도록 수정
    if (m_enemy.left( ) < 0) {
        dx = -dx; // x축 방향 반전
        m_enemy.moveLeft(0);
    }
    if (m_enemy.right( ) > width( )) {
        dx = -dx; // x축 방향 반전
        m_enemy.moveRight(width( ));
    }
    if (m_enemy.top( ) < 0) {
        dy = -dy; // y축 방향 반전
        m_enemy.moveTop(0);
    }
    if (m_enemy.bottom( ) > height( )) {
        dy = -dy; // y축 방향 반전
        m_enemy.moveBottom(height( ));
    }

    // 충돌 검사: 플레이어와 공이 충돌했는지 확인
    if (m_player.intersects(m_enemy)) {
        m_score += 10; // 점수 증가
        resetEnemy( ); // 공의 위치 재설정
    }
}

void PongGame::resetEnemy( )
{
    // 공을 화면 내 랜덤 위치로 이동: x 좌표 (화면 너비 - 공의 너비)
    int x = QRandomGenerator::global( )->bounded(width( ) - m_enemy.width( ));

    // y 좌표 (화면 높이 - 공의 높이)
    int y = QRandomGenerator::global( )->bounded(height( ) - m_enemy.height( ));
    m_enemy.moveTo(x, y); // 적을 새로운 좌표로 이동
}
