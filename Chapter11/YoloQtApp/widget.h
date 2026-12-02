#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>
#include <QImage>

class VideoThread;

class Widget : public QWidget {
    Q_OBJECT
    public:
        Widget (QWidget *parent = nullptr);
        ~Widget( );

    protected:
        void closeEvent(QCloseEvent *event) override; // 창 닫기 이벤트 처리

        private slots:
            void updateFrame(const QImage &frame); // 비디오 프레임 업데이트 슬롯
        void updateObjectCount(int count); // 객체 수 업데이트 슬롯

    private:
        // 위젯
        QWidget *centralWidget;
        QVBoxLayout *mainLayout;
        QLabel *videoLabel;
        QLabel *countLabel;

        // 비디오 처리 스레드
        VideoThread *videoThread;
};

#endif // WIDGET_H
