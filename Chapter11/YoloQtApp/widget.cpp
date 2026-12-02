#include "widget.h"
#include "videothread.h"

#include <QPixmap>
#include <QDebug>
#include <QCloseEvent>

Widget::Widget(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle("Qt C++ YOLO Object Detection");
    resize(800, 650); // 초기 창 크기

    mainLayout = new QVBoxLayout(this);
    videoLabel = new QLabel("Initializing Camera...", this);
    videoLabel->setAlignment(Qt::AlignCenter);
    videoLabel->setMinimumSize(640, 480); // 최소 크기 설정
    videoLabel->setStyleSheet("QLabel { background-color : black; color : white; }"); // 배경색 설정
    mainLayout->addWidget(videoLabel);

    countLabel = new QLabel("Detected Objects: 0", this);
    countLabel->setAlignment(Qt::AlignCenter);
    QFont font = countLabel->font( );
    font.setPointSize(14);
    countLabel->setFont(font);
    mainLayout->addWidget(countLabel);

    setLayout(mainLayout);

    // --- 비디오 스레드 생성 및 시작 ---
    videoThread = new VideoThread(this); // 부모를 this로 설정하면 Widget 소멸 시 자동 정리

    // 시그널-슬롯 연결
    connect(videoThread, &VideoThread::frameReady, this, &Widget::updateFrame);
    connect(videoThread, &VideoThread::objectCountUpdated, this, &Widget::updateObjectCount);

    // 스레드 종료 시그널 처리 (선택 사항)
    connect(videoThread, &VideoThread::finished, this, [=]( ){
            qDebug( ) << "Video thread has finished execution.";
            // 필요하다면 여기서 videoThread deleteLater( ) 호출
            });

    connect(videoThread, &VideoThread::finished, videoThread, &QObject::deleteLater);

    // 스레드 종료 후 자동 삭제
    videoThread->start( ); // 스레드 시작
}

Widget::~Widget( )
{
    qDebug( ) << "Widget destructor called.";
}

// 비디오 프레임을 QLabel에 표시하는 슬롯
void Widget::updateFrame(const QImage &frame)
{
    if (!frame.isNull( )) {
        videoLabel->setPixmap(QPixmap::fromImage(frame).scaled(videoLabel->size( ),
                    Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

// 탐지된 객체 수를 QLabel에 업데이트하는 슬롯
void Widget::updateObjectCount(int count)
{
    countLabel->setText(QString("Detected Objects: %1").arg(count));
}

// 창 닫기 이벤트 핸들러
void Widget::closeEvent(QCloseEvent *event)
{
    qDebug( ) << "Close event received. Stopping video thread...";
    if (videoThread && videoThread->isRunning( )) {
        videoThread->stop( ); // 스레드에 정지 요청

        if (!videoThread->wait(3000)) { // 스레드가 종료될 때까지 최대 3초 대기
            qWarning( ) << "Video thread did not finish with itnimeout. Forcing termination (may cause issues).";
        } else {
            qDebug( ) << "Video thread stopped successfully.";
        }
    }

    event->accept( ); // 창 닫기 진행
}
