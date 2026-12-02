#ifndef VIDEOTHREAD_H
#define VIDEOTHREAD_H

#include <QThread>
#include <QImage>
#include <opencv2/opencv.hpp>
#include <hailo/hailort.hpp>
#include <hailo/vdevice.hpp>
#include <hailo/hef.hpp>
#include <hailo/network_group.hpp>
#include <hailo/vstream.hpp>
#include <memory>
#include <vector>
#include <string>

struct Detection {
    float xmin, ymin, xmax, ymax;
    float confidence;
    int class_id;
    std::string label;

    // ExpertHailo 포맷 지원을 위한 생성자
    Detection() : xmin(0), ymin(0), xmax(0), ymax(0), confidence(0), class_id(0) {}
    Detection(float x, float y, float width, float height, float conf, int cls)
        : confidence(conf), class_id(cls) {
            xmin = x - width / 2;
            ymin = y - height / 2;
            xmax = x + width / 2;
            ymax = y + height / 2;
        }
};

class VideoThread : public QThread
{
    Q_OBJECT

    public:
        explicit VideoThread(QObject *parent = nullptr);
        ~VideoThread();
        void stop();

        // AI HAT+를 위한 초기화 및 추론 기능
        bool initHailo(const std::string& model_path, uint32_t width = 640, uint32_t height = 640);
        std::vector<Detection> infer(const uint8_t* rgb_data, size_t size);
        void setActive(bool active);
        bool isActive() const { return m_active; }

    signals:
        void frameReady(const QImage &frame);
        void objectCountUpdated(int count);

    protected:
        void run() override;

    private:
        bool openCamera(); // 카메라 초기화 함수
        bool initializeHailo(const QString &hefPath = "");
        void processWithHailo(cv::Mat &frame);

        // 출력 파싱 함수들
        void parseYOLOOutput(const std::vector<float> &output_data,
                int original_width, int original_height,
                std::vector<Detection> &detections);
        std::vector<Detection> parseHailoNMSOutput(const std::vector<float> &output_data);
        std::vector<Detection> applyNMS(const std::vector<Detection>& detections);
        bool loadClassNames(const std::string &namesPath = "coco.names");
        void drawDetections(cv::Mat &frame, const std::vector<Detection> &detections);

        // Hailo 상태 관리
        hailo_status setupHailo(const std::string& hef_path);
        void cleanupHailo();

        // 멤버 변수
        bool m_running;
        bool m_active = false;
        int m_camera_index = 0;
        cv::VideoCapture m_cap;
        std::vector<std::string> m_class_names;

        // HailoRT Core Objects
        std::unique_ptr<hailort::VDevice> m_vdevice;
        std::shared_ptr<hailort::ConfiguredNetworkGroup> m_network_group;
        std::vector<hailort::InputVStream> m_input_vstreams;
        std::vector<hailort::OutputVStream> m_output_vstreams;
        std::vector<float> m_output_buffer; // 버퍼

        // 크기 설정
        int m_input_width = 640;
        int m_input_height = 640;
};

#endif // VIDEOTHREAD_H
