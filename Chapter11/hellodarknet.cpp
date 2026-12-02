#include "darknet.h" /* darknet 라이브러리 헤더 파일 */
#include <stdio.h>
#include <string.h>
#include <vector>
#include <fstream>
#include <string>

#include <opencv2/opencv.hpp> /* OpenCV 헤더 파일 */

using namespace std;
using namespace cv;

/* 레이블 이름을 파일에서 로드하는 함수 */
vector<string> load_labels(const char* filename)
{
    vector<string> labels; /* 레이블 이름을 저장할 벡터 */
    ifstream file(filename); /* 파일 열기 */
    string line;

    while (getline(file, line)) { /* 파일에서 한 줄씩 읽기 */
        labels.push_back(line); /* 레이블 이름을 벡터에 추가 */
    }

    return labels;
}

/* OpenCV를 사용하여 감지된 객체를 이미지에 그리는 함수 */
void draw_detections_opencv(Mat& image, detection* dets, int num_boxes, float thresh, vector<string>& names)
{
    for (int i = 0; i < num_boxes; ++i) { /* 모든 감지된 박스에 대해 반복 */
        for (size_t j = 0; j < names.size( ); ++j) { /* 모든 클래스에 대해 반복 */
            if (dets[i].prob[j] > thresh) { /* 임곗값을 넘는 경우에만 처리 */
                box b = dets[i].bbox; /* 박스 정보 가져오기 */

                /* 박스 좌표 계산(이미지 크기에 맞게 스케일링) */
                int left = (b.x - b.w/2.) * image.cols;
                int right = (b.x + b.w/2.) * image.cols;
                int top = (b.y - b.h/2.) * image.rows;
                int bot = (b.y + b.h/2.) * image.rows;

                /* 좌표가 이미지 범위를 벗어나지 않도록 조정 */
                if (left < 0) left = 0;
                if (right > image.cols-1) right = image.cols-1;
                if (top < 0) top = 0;
                if (bot > image.rows-1) bot = image.rows-1;

                /* 박스 그리기 */
                rectangle(image, Point(left, top), Point(right ,bot), Scalar(0, 255, 0), 2);

                /* 클래스 이름과 확률값을 레이블로 표시 */
                string label = names[j] + ": " + to_string(dets[i].prob[j]);
                putText(image, label, Point(left, top-10), FONT_HERSHEY_SIMPLEX, 0.5, Scalar(0, 255, 0), 1);
            }
        }
    }
}

int main(int argc, char** argv)
{
    /* YOLO 모델 설정 파일 및 가중치 파일 경로 */
    char* cfg_file = strdup("../cfg/yolov3.cfg"); /* 모델 설정 파일 */
    char* weight_file = strdup("../yolov3.weights"); /* 학습된 가중치 파일 */
    char* names_file = strdup("../data/coco.names"); /* 클래스 레이블(이름) 파일 */

    /* 네트워크 로드 */
    network* net = load_network(cfg_file, weight_file, 0); /* 네트워크 초기화 */
    set_batch_network(net, 1); /* 배치 크기 설정(1로 설정하여 단일 이미지 처리) */

    /* 클래스 레이블(이름) 로드 */
    vector<string> names = load_labels(names_file); /* 클래스 레이블(이름)을 벡터로 로드 */

    /* 이미지 파일 경로 설정(명령줄 인자가 없으면 기본값 "sample.jpg" 사용) */
    char* image_file = (argc > 1) ? strdup(argv[1]) : strdup("sample.jpg");

    /* 이미지 로드 */
    image im = load_image_color(image_file, 0, 0);

    /* 네트워크 입력 크기에 맞게 이미지 크기 조정 */
    image resized = resize_image(im, net->w, net->h);

    /* 객체 감지 수행 */
    float* X = resized.data; /* 크기 조정된 이미지 데이터 */
    [[maybe_unused]] float* predictions = network_predict(*net, X); /* 네트워크 예측 수행 */

    /* 감지 결과 처리 */
    int nboxes = 0; /* 감지된 박스 수 */
    float thresh = 0.5; /* 임곗값(확률이 이 값보다 높은 경우만 처리) */
    float hier_thresh = 0.5; /* 계층적 임곗값 */
    float nms = 0.45; /* NMS(Non-Maximum Suppression) 임곗값 */

    /* 감지된 박스 가져오기 */
    detection* dets = get_network_boxes(net, im.w, im.h, thresh, hier_thresh, 0, 1, &nboxes, 0);
    if (nms) do_nms_sort(dets, nboxes, names.size( ), nms); /* NMS 적용(중복 박스 제거) */

    /* OpenCV를 사용하여 감지된 객체를 이미지에 그리기 */
    Mat frame = imread(image_file, IMREAD_COLOR); /* 원본 이미지 로드 */
    draw_detections_opencv(frame, dets, nboxes, thresh, names); /* 감지된 객체 그리기 */

    /* 결과 이미지 저장 */
    char* output_image_file = strdup("./output.jpg"); /* 출력 파일 경로 */
    imwrite(output_image_file, frame); /* 이미지 저장 */
    printf("Saved detection result to %s\n", output_image_file); /* 저장 완료 메시지 출력 */

    /* 메모리 해제 */
    free_image(im); /* 이미지 메모리 해제 */
    free_image(resized); /* 크기 조정된 이미지 메모리 해제 */
    free_detections(dets, nboxes); /* 감지 결과 메모리 해제 */
    free_network(*net); /* 네트워크 메모리 해제 */

    /* 동적 할당된 문자열 메모리 해제 */
    free(cfg_file);
    free(weight_file);
    free(names_file);
    free(image_file);
    free(output_image_file);

    return 0;
}
