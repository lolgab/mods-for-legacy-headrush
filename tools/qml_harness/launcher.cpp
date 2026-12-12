// qml_harness launcher: Evil's QML reaches its C++ side through the context object `Evil`, which a QML property cannot
// stand in for (property names are lower case). This creates MockEvil.qml, publishes it as `Evil` and shows the test.
//   launcher <dir holding MockEvil.qml and test_block_details.qml>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <cstdio>

int main(int argc, char** argv)
{
  if (argc != 2)
  {
    std::fprintf(stderr, "usage: launcher <work dir>\n");
    return 2;
  }
  QGuiApplication app(argc, argv);
  const QString dir = QString::fromLocal8Bit(argv[1]);
  QQuickView view;
  QQmlEngine* engine = view.engine();
  QObject::connect(engine, &QQmlEngine::quit, &app, &QGuiApplication::quit, Qt::QueuedConnection);
  QQmlComponent mock(engine, QUrl::fromLocalFile(dir + "/MockEvil.qml"));
  QObject* evil = mock.create();
  if (!evil)
  {
    std::fprintf(stderr, "MockEvil.qml: %s\n", qPrintable(mock.errorString()));
    return 1;
  }
  engine->rootContext()->setContextProperty("Evil", evil);
  view.setSource(QUrl::fromLocalFile(dir + "/test_block_details.qml"));
  if (view.status() != QQuickView::Ready)
    return 1;
  view.show();
  return app.exec();
}
