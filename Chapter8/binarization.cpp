#include <opencv2/opencv.hpp>

using namespace cv;

int main( )
{
    /* 이미지 불러오기 (그레이스케일로 변환) */
    Mat image = imread("lena.bmp", IMREAD_GRAYSCALE);
    Mat binaryImage; /* 이진화 결과를 저장할 Mat 객체 */

    /* Otsu의 이진화 적용 */double thresh = 0;
    double maxval = 255;
    threshold(image, binaryImage, thresh, maxval, THRESH_BINARY + THRESH_OTSU);

    /* 결과 저장 또는 출력 */
    imwrite("otsu_binary_image.jpg", binaryImage);
    imshow("Otsu Binary Image", binaryImage);

    waitKey(0);
    destroyAllWindows( );

    return 0;
}
