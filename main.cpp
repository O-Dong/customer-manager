#include <QApplication>
#include <QFile>
#include <QFontDatabase>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    // 저장 경로(AppDataLocation)를 정하는 데 쓰이므로 MainWindow 생성 전에 설정
    QApplication::setApplicationName("CustomerManager");
    QApplication::setApplicationVersion("1.1");

    // OS마다 다르게 보이지 않도록 Fusion 스타일 + 리소스의 스타일시트 적용
    QApplication::setStyle("Fusion");
    QFile qss(":/styles/app.qss");
    if (qss.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));

#ifdef Q_OS_WASM
    // 브라우저 빌드에는 한글 글꼴이 없어서 리소스의 나눔고딕을 기본 글꼴로 사용
    const int fontId = QFontDatabase::addApplicationFont(":/fonts/NanumGothic.ttf");
    const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
    if (!families.isEmpty())
        QApplication::setFont(QFont(families.first(), 10));
#endif

    MainWindow window;
    window.show();
    return app.exec();
}
