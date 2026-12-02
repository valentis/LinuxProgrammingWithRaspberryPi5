#ifndef VIDEOTHREAD_H
#define VIDEOTHREAD_H

#include <QThread>
#include <QImage>
#include <QMetaType>
#include <opencv2/opencv.hpp>
#include <opencv2/dnn.hpp>
#include <vector>
#include <string>

// QImage를 시그널/슬롯에서 사용하기 위해 메타 타입 등록
Q_DECLARE_METATYPE(cv::Mat) // cv::Mat도 필요하면 등록
class VideoThread : public QThread {
    Q_OBJECT
    public:
        explicit VideoThread(QObject *parent = nullptr);
        ~VideoThread( ) override;
        void stop( ); // 스레드 종료 요청

    signals:
        void frameReady(const QImage &frame); // 처리된 프레임 전달 시그널
        void objectCountUpdated(int count); // 객체 수 업데이트 시그널

    protected:
        void run( ) override; // 스레드 메인 함수

    private:
        volatile bool running; // 스레드 실행 상태 플래그

    // YOLO 설정
    const std::string cfgPath = "models/yolov4-tiny.cfg"; // 모델 파일 경로 수정 필요
    const std::string weightsPath = "models/yolov4-tiny.weights";
    const std::string namesPath = "models/coco.names";
    const float confThreshold = 0.5f;
    const float nmsThreshold = 0.4f;
    const int inputWidth = 416;
    const int inputHeight = 416;
    const int cameraIndex = 0; // OpenCV를 위한 카메라 인덱스

    cv::dnn::Net net; // cnn 모듈의 네트워크
    std::vector<std::string> classNames;
    std::vector<std::string> outputLayerNames;

    bool loadModel( ); // 모델을 불러오는 메서드
    void processFrame(cv::Mat &frame); // 프레임을 처리하는 메서드
    void postprocess(cv::Mat &frame, const std::vector<cv::Mat> &outs);
    void drawPred(int classId, float conf, int left, int top, int right, int bottom, cv::Mat &frame);
};

#endif // VIDEOTHREAD_H
