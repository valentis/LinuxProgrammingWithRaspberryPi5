#include "videothread.h"
#include <QDebug>
#include <fstream>

VideoThread::VideoThread(QObject *parent) : QThread(parent), running(false)
{
}

VideoThread::~VideoThread( )
{
    stop( ); // 소멸자에서 스레드 정지 보장
    wait( ); // 스레드가 완전히 종료될 때까지 대기
}

void VideoThread::stop( )
{
    qDebug( ) << "Requesting video thread stop...";
    running = false;
}

bool VideoThread::loadModel( )
{
    try {
        net = cv::dnn::readNetFromDarknet(cfgPath, weightsPath);
        net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);

        qInfo( ) << "YOLO model loaded successfully from" << QString::fromStdString(cfgPath) <<
            "and" << QString::fromStdString(weightsPath);

        // 출력 레이어 이름 가져오기
        outputLayerNames = net.getUnconnectedOutLayersNames( );
        qInfo( ) << "Output layers:";
        for(const auto& name : outputLayerNames) {
            qInfo( ) << " - " << QString::fromStdString(name);
        }
    } catch (const cv::Exception& e) {
        qCritical( ) << "Error loading YOLO model: " << e.what ();
        return false;
    } catch (const std::exception& e) {
        qCritical( ) << "Standard exception loading YOLO model: " << e.what( );
        return false;
    } catch (...) {
        qCritical( ) << "Unknown exception loading YOLO model.";
            return false;
    }

    // 클래스 이름 로드
    std::ifstream ifs(namesPath.c_str( ));
    if (!ifs.is_open( )) {
        qCritical( ) << "Error opening class names file:" << QString::fromStdString(namesPath);
        return false;
    }

    std::string line;
    while (std::getline(ifs, line)) {
        classNames.push_back(line);
    }

    ifs.close( );
    qInfo( ) << "Loaded" << classNames.size( ) << "class names.";

    return true;
}

void VideoThread::run( )
{
    running = true;
    qInfo( ) << "Video thread started.";

    if (!loadModel( )) {
        qCritical( ) << "Failed to load YOLO model. Thread exiitng.";
        running = false; // 모델 로드 실패 시 스레드 종료
        return;
    }

    cv::VideoCapture cap;
    if (!cap.open(cameraIndex)) {
        qCritical( ) << "Error: Cannot open camera with index" << cameraIndex;
        running = false; // 카메라 열기 실패 시 스레드 종료
        return;
    }

    qInfo( ) << "Camera" << cameraIndex << "opened successfully.";

    cv::Mat frame;
    while (running) {
        cap.read(frame); // 또는 cap >> frame;

        if (frame.empty( )) {
            qWarning( ) << "Error: Captured empty frame.";
            QThread::msleep(50); // 잠시 대기 후 다시 시도
            continue; // 또는 break; 로 루프 종료
        }

        processFrame(frame); // 프레임 처리 및 객체 탐지
                             // OpenCV Mat (BGR) -> QImage (RGB) 변환
        cv::Mat rgbFrame;
        cv::cvtColor(frame, rgbFrame, cv::COLOR_BGR2RGB);
        QImage qimg(rgbFrame.data, rgbFrame.cols, rgbFrame.rows, static_cast<int>(rgbFrame.step),
                QImage::Format_RGB888);

        // QImage는 내부 데이터를 공유할 수 있으므로, emit 전에 복사본을 만드는 것이 안전함
        // (특히 다른 스레드에서 원본 Mat이 변경될 가능성이 있을 때)
        emit frameReady(qimg.copy( ));
        // QThread::msleep(10); // 스레드가 너무 빠르면 약간의 지연(선택 사항)
    }

    cap.release( ); // 자원 해제
    qInfo( ) << "Camera released.";
    qInfo( ) << "Video thread finished.";
}

void VideoThread::processFrame(cv::Mat &frame)
{
    // 1. 전처리: Blob 생성
    cv::Mat blob;
    cv::dnn::blobFromImage(frame, blob, 1 / 255.0, cv::Size(inputWidth, inputHeight), cv::Scalar(0, 0, 0),
                           true, false);

    // 2. 네트워크 입력 설정 및 순방향 전파
    net.setInput(blob);
    std::vector<cv::Mat> outs;
    net.forward(outs, outputLayerNames); // 지정된 출력 레이어에서 결과 얻기

    // 3. 탐지 결과 후처리
    postprocess(frame, outs);
}

void VideoThread::postprocess(cv::Mat &frame, const std::vector<cv::Mat> &outs)
{
    std::vector<int> classIds;
    std::vector<float> confidences;
    std::vector<cv::Rect> boxes;

    for (const auto& out : outs) {
        // 각 출력 레이어(out)는 [batchSize, numClasses + 5, numAnchosr * gridH * gridW] 형태
        // 또는 [batchSize, numAnchors * gridH * gridW, numClassse + 5] 형태 (YOLOv3/v4)
        // 일반적으로 [N x (5 + numClasses)] 형태의 행렬로 처리
        float* data = (float*)out.data;

        for (int i = 0; i < out.rows; ++i, data += out.cols) {
            cv::Mat scores = out.row(i).colRange(5, out.cols); // 클래스 점수 부분
            cv::Point classIdPoint;
            double confidence;

            // 최대 점수를 가진 클래스 찾기
            cv::minMaxLoc(scores, nullptr, &confidence, nullptr, &classIdPoint);
            if (confidence > confThreshold) {
                int centerX = (int)(data[0] * frame.cols);
                int centerY = (int)(data[1] * frame.rows);
                int width = (int)(data[2] * frame.cols);
                int height = (int)(data[3] * frame.rows);
                int left = centerX - width / 2;
                int top = centerY - height / 2;

                classIds.push_back(classIdPoint.x);
                confidences.push_back((float)confidence);
                boxes.push_back(cv::Rect(left, top, width, height));
            }
        }
    }

    // 4. Non-Maximum Suppression 적용
    std::vector<int> indices;
    cv::dnn::NMSBoxes(boxes, confidences, confThreshold, nmsThreshold, indices);

    int detectedObjectCount = 0;
    for (int idx : indices) {
        cv::Rect box = boxes[idx];
        drawPred(classIds[idx], confidences[idx], box.x, box.y,
                box.x + box.width, box.y + box.height, frame);
        detectedObjectCount++;
    }

    // 탐지된 객체 수 시그널 발생
    emit objectCountUpdated(detectedObjectCount);
}

// 바운딩 박스와 라벨 그리기 함수
void VideoThread::drawPred(int classId, float conf, int left, int top, int right, int bottom, cv::Mat &frame)
{
    cv::rectangle(frame, cv::Point(left, top), cv::Point(right, bottom), cv::Scalar(0, 255, 0), 2);

    // 라벨 텍스트 생성
    std::string label = cv::format("%.2f", conf);
    if (!classNames.empty( ) && classId >= 0 && static_cast<size_t>(classId) < classNames.size( )) {
        label = classNames[classId] + ": " + label;
    } else {
        label = "ID " + std::to_string(classId) + ": " + label;
    }

    // 라벨 배경 및 텍스트 그리기
    int baseLine;
    cv::Size labelSize = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseLine);
    top = std::max(top, labelSize.height); // 상단 경계 확인
    cv::rectangle(frame, cv::Point(left, top - labelSize.height - baseLine),
            cv::Point(left + labelSize.width, top), cv::Scalar(0, 255, 0), cv::FILLED);
    cv::putText(frame, label, cv::Point(left, top - baseLine), cv::FONT_HERSHEY_SIMPLEX, 0.5,
            cv::Scalar(0, 0, 0), 1, cv::LINE_AA);
}
