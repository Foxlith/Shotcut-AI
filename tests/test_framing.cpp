/*
 * Copyright (c) 2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "ai/framing.h"

#include <QPainter>
#include <QtTest>

// Following a subject for a 9:16 frame, with made-up pictures of 192x108.
class TestFraming : public QObject
{
    Q_OBJECT

private:
    static constexpr int kWidth = 192;
    static constexpr int kHeight = 108;
    // A 9:16 window of a 16:9 picture.
    static constexpr double kWindow = (9.0 / 16.0) / (16.0 / 9.0);

    /// A gray room with a person (a skin-colored block) whose center is at \a x (0 to 1).
    static QImage scene(double x, QColor background = QColor(90, 95, 100))
    {
        QImage image(kWidth, kHeight, QImage::Format_RGB32);
        image.fill(background);
        QPainter painter(&image);
        // Some detail on the left wall, which is not the subject.
        painter.fillRect(4, 10, 6, 80, QColor(200, 200, 200));
        const int width = 24;
        painter.fillRect(int(x * kWidth) - width / 2, 30, width, 60, QColor(224, 172, 135));
        return image;
    }

private slots:
    void interestIsWhereThePersonIs()
    {
        const auto columns = Framing::interest(scene(0.7), scene(0.66));
        QCOMPARE(columns.size(), kWidth);
        const auto peak = std::max_element(columns.begin(), columns.end()) - columns.begin();
        QVERIFY2(qAbs(peak / double(kWidth) - 0.7) < 0.1, qPrintable(QString::number(peak)));
    }

    void bestCenter()
    {
        QVector<double> columns(kWidth, 0.0);
        for (int x = 150; x < 160; ++x)
            columns[x] = 1.0;
        QVERIFY(qAbs(Framing::bestCenter(columns, kWindow) - 155.0 / kWidth) < 0.12);
        // Nothing interesting: the middle.
        QCOMPARE(Framing::bestCenter(QVector<double>(kWidth, 0.0), kWindow), 0.5);
        QVERIFY(qAbs(Framing::bestCenter(QVector<double>(kWidth, 1.0), kWindow) - 0.5) < 0.01);
    }

    void followsAWalkCalmly()
    {
        // 6 s, a frame every 0.5 s: the person walks from 0.2 to 0.8 of the width.
        QList<QImage> frames;
        for (int i = 0; i <= 12; ++i)
            frames << scene(0.2 + 0.05 * i);
        const auto path = Framing::follow(frames, kWindow, 0.5);
        QCOMPARE(path.centers.size(), frames.size());
        for (int i = 1; i < path.centers.size(); ++i) {
            // Never back, never faster than the pan limit.
            QVERIFY(path.centers.at(i) >= path.centers.at(i - 1) - 1e-9);
            QVERIFY(path.centers.at(i) - path.centers.at(i - 1) <= 0.11 + 1e-9);
            QVERIFY(!path.cuts.at(i));
        }
        // The person stays inside the window, which is about 0.32 of the width.
        for (int i = 0; i < frames.size(); ++i) {
            const double person = 0.2 + 0.05 * i;
            QVERIFY2(qAbs(person - path.centers.at(i)) < kWindow / 2,
                     qPrintable(QStringLiteral("%1: %2").arg(i).arg(path.centers.at(i))));
        }
        QVERIFY(path.centers.first() < 0.35);
        QVERIFY(path.centers.last() > 0.65);
    }

    void stillShotStaysStill()
    {
        QList<QImage> frames;
        for (int i = 0; i < 8; ++i)
            frames << scene(i % 2 ? 0.52 : 0.5);
        const auto path = Framing::follow(frames, kWindow, 0.5);
        for (int i = 1; i < path.centers.size(); ++i)
            QCOMPARE(path.centers.at(i), path.centers.at(1));
    }

    void jumpsAtACut()
    {
        QList<QImage> frames;
        for (int i = 0; i < 4; ++i)
            frames << scene(0.2);
        // Another shot: another room and the person on the right.
        for (int i = 0; i < 4; ++i)
            frames << scene(0.8, QColor(20, 30, 200));
        const auto path = Framing::follow(frames, kWindow, 0.5);
        QVERIFY(path.cuts.at(4));
        QVERIFY(path.centers.at(3) < 0.35);
        QVERIFY2(path.centers.at(4) > 0.65, qPrintable(QString::number(path.centers.at(4))));
    }
};

QTEST_GUILESS_MAIN(TestFraming)
#include "test_framing.moc"
