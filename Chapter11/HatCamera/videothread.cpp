#include "videothread.h"

#include <QDebug>
#include <fstream>
#include <chrono>
#include <iostream>
#include <algorithm>

using namespace hailort;

VideoThread::VideoThread(QObject *parent) : QThread(parent), m_running(false)
{
}

VideoThread::~VideoThread()
{
    stop();
    wait();
    cleanupHailo();
}

bool VideoThread::openCamera()
{
    m_cap.open(m_camera_index, cv::CAP_V4L2);
    if (!m_cap.isOpened()) {
        for (int i = 1; i <= 2; i++) {
            qDebug() << "Trying camera index" << i;
            m_cap.open(i, cv::CAP_V4L2);
            if (m_cap.isOpened()) {
                m_camera_index = i;
                break;
            }
        }

        if (!m_cap.isOpened()) {
            qCritical() << "Failed to open any camera";
            return false;
        }
    }

    m_cap.set(cv::CAP_PROP_FRAME_WIDTH, 640);
    m_cap.set(cv::CAP_PROP_FRAME_HEIGHT, 480);
    m_cap.set(cv::CAP_PROP_FPS, 30);
    m_cap.set(cv::CAP_PROP_BUFFERSIZE, 1); // 버퍼 지연 방지

    return true;
}

bool VideoThread::initializeHailo(const QString &hefPath)
{
    return initHailo(hefPath.toStdString());
}

bool VideoThread::initHailo(const std::string& model_path, uint32_t width, uint32_t height)
{
    m_input_width = width;
    m_input_height = height;

    if (setupHailo(model_path) != HAILO_SUCCESS) {
        qCritical() << "Failed to setup Hailo device.";
        return false;
    }

    m_active = true;
    return true;
}

void VideoThread::setActive(bool active)
{
    m_active = active;
}

hailo_status VideoThread::setupHailo(const std::string& hef_path)
{
    try {
        auto vdevice_exp = VDevice::create();
        if (!vdevice_exp) return vdevice_exp.status();
        m_vdevice = vdevice_exp.release();

        auto hef_exp = Hef::create(hef_path);
        if (!hef_exp) return hef_exp.status();
        auto hef = hef_exp.release();

        auto configure_params_exp = m_vdevice->create_configure_params(hef);
        if (!configure_params_exp) return configure_params_exp.status();
        auto configure_params = configure_params_exp.release();

        auto network_groups_exp = m_vdevice->configure(hef, configure_params);
        if (!network_groups_exp) return network_groups_exp.status();
        auto network_groups = network_groups_exp.release();
        m_network_group = network_groups[0];

        // 입력: 사용자는 UINT8(0~255)을 줄 테니, 모델에 맞춰 자동 변환하라
        auto input_params_exp = m_network_group->make_input_vstream_params(
                true, HAILO_FORMAT_TYPE_UINT8, HAILO_FORMAT_ORDER_NHWC, HAILO_FORMAT_TYPE_UINT8);
        if (!input_params_exp) return input_params_exp.status();
        auto input_params = input_params_exp.release();

        // FLOAT32로 설정해야 파싱 코드의 float* 해석이 정상 작동함
        auto output_params_exp = m_network_group->make_output_vstream_params(
                false, HAILO_FORMAT_TYPE_FLOAT32, HAILO_FORMAT_ORDER_NHWC, HAILO_FORMAT_TYPE_FLOAT32);
        if (!output_params_exp) return output_params_exp.status();
        auto output_params = output_params_exp.release();

        auto inputs_exp = VStreamsBuilder::create_input_vstreams(*m_network_group, input_params);
        m_input_vstreams = inputs_exp.release();

        auto outputs_exp = VStreamsBuilder::create_output_vstreams(*m_network_group, output_params);
        m_output_vstreams = outputs_exp.release();

        loadClassNames();

        return HAILO_SUCCESS;
    } catch (...) { return HAILO_INTERNAL_FAILURE; }
}

bool VideoThread::loadClassNames(const std::string &namesPath)
{
    std::ifstream file(namesPath);
    if (!file.is_open()) {
        // 기본 COCO 클래스 이름
        const char* default_classes[] = {
            "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck",
            "boat", "traffic light", "fire hydrant", "stop sign", "parking meter", "bench",
            "bird", "cat", "dog", "horse", "sheep", "cow", "elephant", "bear", "zebra",
            "giraffe", "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee",
            "skis", "snowboard", "sports ball", "kite", "baseball bat", "baseball glove",
            "skateboard", "surfboard", "tennis racket", "bottle", "wine glass", "cup",
            "fork", "knife", "spoon", "bowl", "banana", "apple", "sandwich", "orange",
            "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair", "couch",
            "potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse",
            "remote", "keyboard", "cell phone", "microwave", "oven", "toaster", "sink",
            "refrigerator", "book", "clock", "vase", "scissors", "teddy bear", "hair drier",
            "toothbrush"
        };

        for (int i = 0; i < 80; ++i) {
            m_class_names.push_back(default_classes[i]);
        }

        return true;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty()) {
            m_class_names.push_back(line);
        }
    }

    return true;
}

std::vector<Detection> VideoThread::infer(const uint8_t* rgb_data, size_t size)
{
    if (!m_active || !m_vdevice || m_input_vstreams.empty()) {
        return {};
    }

    // 1. 입력 전송
    auto status = m_input_vstreams[0].write(
            MemoryView(const_cast<void*>(reinterpret_cast<const void*>(rgb_data)), size)
            );
    if (status != HAILO_SUCCESS) {
        qWarning() << "Failed to write to input vstream:" << status;
        return {};
    }

    // 2. 출력 수신
    auto& output_stream = m_output_vstreams[0];
    size_t output_frame_size = output_stream.get_frame_size();
    size_t num_floats = output_frame_size / sizeof(float);

    if (m_output_buffer.size() != num_floats) {
        m_output_buffer.resize(num_floats);
    }

    status = output_stream.read(MemoryView(m_output_buffer.data(), output_frame_size));
    if (status != HAILO_SUCCESS) {
        qWarning() << "Failed to read from output vstream:" << status;
        return {};
    }

    // 3. 출력 파싱
    return parseHailoNMSOutput(m_output_buffer);
}

std::vector<Detection> VideoThread::parseHailoNMSOutput(const std::vector<float> &output_data)
{
    std::vector<Detection> detections;

    constexpr int NUM_CLASSES = 80;
    constexpr int MAX_BOXES_PER_CLASS = 100;
    constexpr float SCORE_THRESHOLD = 0.10f;
    const int stride_per_class = 1 + MAX_BOXES_PER_CLASS * 5;
    if ((int)output_data.size() < stride_per_class * NUM_CLASSES) {
        qWarning() << "Hailo output size mismatch:"
            << output_data.size();
        return detections;
    }

    for (int class_id = 0; class_id < NUM_CLASSES; ++class_id) {
        const float *class_ptr =
            &output_data[class_id * stride_per_class];

        int count = static_cast<int>(class_ptr[0]);
        if (count <= 0) continue;

        count = std::min(count, MAX_BOXES_PER_CLASS);
        const float *boxes = class_ptr + 1;

        for (int i = 0; i < count; ++i) {
            const float *b = boxes + i * 5;
            float y_min = b[0];
            float x_min = b[1];
            float y_max = b[2];
            float x_max = b[3];
            float score = b[4];

            if (score < SCORE_THRESHOLD) continue;

            Detection det;
            det.class_id = class_id;
            det.confidence = score;
            det.xmin = x_min;
            det.ymin = y_min;
            det.xmax = x_max;
            det.ymax = y_max;

            if (class_id < (int)m_class_names.size())
                det.label = m_class_names[class_id];
            detections.push_back(det);
        }
    }

    return applyNMS(detections);
}

// 비최대 억제 적용
std::vector<Detection> VideoThread::applyNMS(const std::vector<Detection>& detections)
{
    if (detections.empty()) return {};

    std::vector<Detection> filtered_detections;
    std::vector<bool> suppressed(detections.size(), false);

    // 신뢰도 기준으로 정렬
    std::vector<size_t> indices(detections.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::sort(indices.begin(), indices.end(),
            [&detections](size_t i, size_t j) {
            return detections[i].confidence > detections[j].confidence;
            });

    for (size_t i = 0; i < indices.size(); ++i) {
        size_t idx_i = indices[i];
        if (suppressed[idx_i]) continue;

        filtered_detections.push_back(detections[idx_i]);

        for (size_t j = i + 1; j < indices.size(); ++j) {
            size_t idx_j = indices[j];
            if (suppressed[idx_j]) continue;

            // IoU 계산
            float inter_x1 = std::max(detections[idx_i].xmin, detections[idx_j].xmin);
            float inter_y1 = std::max(detections[idx_i].ymin, detections[idx_j].ymin);
            float inter_x2 = std::min(detections[idx_i].xmax, detections[idx_j].xmax);
            float inter_y2 = std::min(detections[idx_i].ymax, detections[idx_j].ymax);

            if (inter_x2 <= inter_x1 || inter_y2 <= inter_y1) continue;

            float inter_area = (inter_x2 - inter_x1) * (inter_y2 - inter_y1);
            float area_i = (detections[idx_i].xmax - detections[idx_i].xmin) *
                (detections[idx_i].ymax - detections[idx_i].ymin);
            float area_j = (detections[idx_j].xmax - detections[idx_j].xmin) *
                (detections[idx_j].ymax - detections[idx_j].ymin);
            float iou = inter_area / (area_i + area_j - inter_area);

            if (iou > 0.5f) suppressed[idx_j] = true;
        }
    }

    return filtered_detections;
}

void VideoThread::processWithHailo(cv::Mat &frame)
{
    try {
        // 1. RGB로 변환 (rpicam-hello와 동일 조건)
        cv::Mat rgb_frame;
        cv::cvtColor(frame, rgb_frame, cv::COLOR_BGR2RGB);
        cv::Mat resized;
        cv::resize(rgb_frame, resized, cv::Size(m_input_width, m_input_height));

        // 2. 추론
        size_t input_size = resized.total() * resized.elemSize();
        auto detections = infer(resized.data, input_size);

        // 3. 좌표 스케일링
        std::vector<Detection> scaled_detections;
        for (const auto& det : detections) {
            Detection scaled_det = det;
            scaled_det.xmin *= frame.cols;
            scaled_det.ymin *= frame.rows;
            scaled_det.xmax *= frame.cols;
            scaled_det.ymax *= frame.rows;
            scaled_detections.push_back(scaled_det);
        }

        drawDetections(frame, scaled_detections);
        emit objectCountUpdated(static_cast<int>(scaled_detections.size()));
    } catch (const std::exception &e) {
        qWarning() << "Error in Hailo processing:" << e.what();
    }
}

void VideoThread::run()
{
    m_running = true;
    if (!openCamera()) {
        qCritical() << "Failed to open camera";
        m_running = false;
        return;
    }

    bool hailo_available = false; // Hailo 초기화
    std::vector<std::string> model_paths = { // 여러 모델 경로 시도
        "/opt/hailo/models/yolov11n.hef", // 실제 있는 파일로 설정
        "/opt/hailo/models/yolov8n.hef",
    };

    for (const auto& path : model_paths) {
        cleanupHailo(); // 이전 시도의 리소스를 먼저 정리
        hailo_available = initHailo(path);

        if (hailo_available) {
            break;
        }

        QThread::msleep(100); // 실패 시 잠시 대기(장치 상태 안정화)
    }

    if (!hailo_available)
        qWarning() << "Hailo initialization failed. Running without AI acceleration.";

    cv::Mat frame;
    while (m_running) {
        if (!m_cap.read(frame) || frame.empty()) {
            qWarning() << "Camera read timeout. Attempting to reconnect...";
            continue;
        }

        if (hailo_available && m_active) { // Hailo로 처리(사용 가능한 경우)
            processWithHailo(frame);
        } else {
            emit objectCountUpdated(0);
        }

        // 프레임 표시 (박스가 그려진 processed_frame 사용)
        cv::Mat rgb_frame;
        cv::cvtColor(frame, rgb_frame, cv::COLOR_BGR2RGB);
        QImage qimg(rgb_frame.data, rgb_frame.cols, rgb_frame.rows,
                static_cast<int>(rgb_frame.step), QImage::Format_RGB888);

        emit frameReady(qimg.copy());

        QThread::msleep(1); // 안정화를 위한 약간의 대기
    }

    m_cap.release();
}

void VideoThread::drawDetections(cv::Mat &frame, const std::vector<Detection> &detections)
{
    for (const auto &det : detections) {
        // 좌표가 화면 밖으로 나가지 않도록 보정 (0 ~ width/height)
        int x1 = std::max(0, std::min((int)det.xmin, frame.cols - 1));
        int y1 = std::max(0, std::min((int)det.ymin, frame.rows - 1));
        int x2 = std::max(0, std::min((int)det.xmax, frame.cols - 1));
        int y2 = std::max(0, std::min((int)det.ymax, frame.rows - 1));

        if (x2 <= x1 || y2 <= y1) continue;

        cv::rectangle(frame, cv::Point(x1, y1), cv::Point(x2, y2), cv::Scalar(0, 255, 0), 2);

        std::string label = det.label + ": " + std::to_string(det.confidence).substr(0, 4);
        int baseline;
        cv::Size label_size = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseline);

        // 라벨이 화면 상단 밖으로 나가지 않게 조정
        int label_y = std::max(label_size.height, y1);
        cv::rectangle(frame, cv::Point(x1, label_y - label_size.height - baseline),
                cv::Point(x1 + label_size.width, label_y), cv::Scalar(0, 255, 0), cv::FILLED);
        cv::putText(frame, label, cv::Point(x1, label_y - baseline + 5),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 1);
    }
}

void VideoThread::cleanupHailo()
{
    m_input_vstreams.clear();
    m_output_vstreams.clear();
    m_output_buffer.clear();
    m_network_group.reset();
    m_vdevice.reset();
}

void VideoThread::stop()
{
    m_running = false;
}
