/**
 * @file main.cpp
 * @brief Qt6 application demonstrating Splot widget embedding
 *
 * This example shows how to embed Splot's GPU-accelerated rendering
 * inside a Qt6 application using QOpenGLWidget.
 *
 * Build with: cmake -DSPLOT_BUILD_QT_EXAMPLES=ON ..
 */

#include "splot_widget.h"

#include <QApplication>
#include <QMainWindow>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>

int main(int argc, char* argv[]) {
  // Set OpenGL version before creating QApplication
  QSurfaceFormat format;
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
  format.setDepthBufferSize(24);
  format.setStencilBufferSize(8);
  QSurfaceFormat::setDefaultFormat(format);

  QApplication app(argc, argv);

  // Create main window
  QMainWindow window;
  window.setWindowTitle("Splot + Qt6 Integration Example");
  window.resize(1280, 720);

  // Central widget with layout
  QWidget* central = new QWidget();
  QVBoxLayout* layout = new QVBoxLayout(central);

  // Info label
  QLabel* label = new QLabel("This is a Qt6 QOpenGLWidget with Splot/Sokol rendering.\n"
                             "The triangles animate independently of Qt's event loop.");
  label->setAlignment(Qt::AlignCenter);
  layout->addWidget(label);

  // Splot rendering widget
  SplotWidget* splotWidget = new SplotWidget();
  splotWidget->setMinimumSize(800, 600);
  layout->addWidget(splotWidget, 1);  // Stretch factor 1

  // Control buttons
  QHBoxLayout* buttonLayout = new QHBoxLayout();

  QPushButton* pauseBtn = new QPushButton("Pause");
  QObject::connect(pauseBtn, &QPushButton::clicked, [splotWidget, pauseBtn]() {
    static bool paused = false;
    paused = !paused;
    splotWidget->setTargetFps(paused ? 0 : 60);
    pauseBtn->setText(paused ? "Resume" : "Pause");
  });
  buttonLayout->addWidget(pauseBtn);

  QPushButton* closeBtn = new QPushButton("Close");
  QObject::connect(closeBtn, &QPushButton::clicked, &app, &QApplication::quit);
  buttonLayout->addWidget(closeBtn);

  layout->addLayout(buttonLayout);

  window.setCentralWidget(central);
  window.show();

  return app.exec();
}
