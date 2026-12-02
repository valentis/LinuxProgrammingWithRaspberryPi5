#include <QApplication>
#include <QMessageBox>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    // 버튼들을 StandardButton 플래그로 지정
    QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel;

    // 기본 버튼을 QMessageBox::Yes로 지정
    QMessageBox::StandardButton defaultButton = QMessageBox::Yes;
    QMessageBox::StandardButton result = QMessageBox::question(nullptr, "Question", "Message", buttons,
            defaultButton);
    if(result == QMessageBox::Yes) {
        qDebug("Yes\n");
        app.quit( );
    } else if(result == QMessageBox::No) {
        qDebug("No\n");
    } else if (result == QMessageBox::Cancel) {
        qDebug("Cancel\n");
    }

    return app.exec();
}
