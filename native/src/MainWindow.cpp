#include "MainWindow.h"
#include <QFileDialog>
#include <QDateTime>
#include <QDir>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QButtonGroup>
#include <QStatusBar>
#include <QFileInfo>
#include <QMimeData>
#include <QUrl>
#include <QStyle>
#include <climits>
#include <algorithm>
#include <QSettings>
#include <QTimer>
#include <QElapsedTimer>
#include <QProgressBar>
#include <QDial>
#include <QDialog>
#include <QTextBrowser>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QMouseEvent>
#include <QPolygonF>
#include <QMenuBar>
#include <QAction>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QListWidget>
#include <QSignalBlocker>
#include <QDockWidget>
#include <QStackedWidget>
#include <QDrag>
#include "WaveformWidget.h"
#include <utility>
#include <functional>
#include <cmath>
#include <memory>


class TrackLibraryWidget final : public QListWidget
{
public:
    explicit TrackLibraryWidget(QWidget *parent = nullptr) : QListWidget(parent)
    {
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setDefaultDropAction(Qt::CopyAction);
        setAlternatingRowColors(true);
        setToolTip("Arrastra una o varias canciones desde aquí hasta el DECK A o el DECK B.");
    }
protected:
    void startDrag(Qt::DropActions) override
    {
        QList<QUrl> urls;
        for (auto *item : selectedItems()) {
            const QString path = item->data(Qt::UserRole).toString();
            if (!path.isEmpty()) urls.push_back(QUrl::fromLocalFile(path));
        }
        if (urls.isEmpty()) return;
        auto *mime = new QMimeData;
        mime->setUrls(urls);
        auto *drag = new QDrag(this);
        drag->setMimeData(mime);
        drag->exec(Qt::CopyAction);
    }
};

class ControllerPhotoFrame final : public QFrame
{
public:
    explicit ControllerPhotoFrame(QWidget *parent = nullptr) : QFrame(parent)
    {
        setFrameShape(QFrame::NoFrame);
        photo_.load(":/branding/controller-photo.jpg");
        if (!photo_.isNull()) {
            const QPixmap rotated = photo_.transformed(QTransform().rotate(90), Qt::SmoothTransformation);
            // The source is a portrait phone photo. Crop to the controller body,
            // excluding the desk, laptop and loose cables around its edges.
            const QRect bodyRect(qRound(rotated.width() * 0.158), 0,
                                 qRound(rotated.width() * 0.673), rotated.height());
            photo_ = rotated.copy(bodyRect);
        }
        setAttribute(Qt::WA_OpaquePaintEvent);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(8, 10, 18));
        if (!photo_.isNull())
            painter.drawPixmap(rect(), photo_);
    }
private:
    QPixmap photo_;
};

class PhotoDial final : public QDial
