#pragma once
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLBuffer>
#include <QTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QLabel>
#include <QPainter>
#include <QFont>
#include <QLineEdit>
#include <QPushButton>
#include <GL/gl.h>
#include <cmath>
#include <vector>
#include "silnik.hpp"
#include "audio.hpp"
#include "fft_synth.hpp"

struct GpuVtx {
    float x, y, z;
    float nx, ny, nz;
    float r, g, b, a;
};

class SphereCanvas : public QOpenGLWidget, protected QOpenGLFunctions {
public:
    std::vector<int> scales = {100, 1000, 15000, 90000, 500000, 1500000, 3000000};
    int scaleIdx = 1;
    int targetPrimes = 1000;
    std::vector<Point3D> pts;
    std::vector<size_t> specialIndices;
    std::vector<uint8_t> inBeamPrev;
    QString currentExpr;

    QLabel* statusLbl = nullptr;
    QLineEdit* countEdit = nullptr;
    QPushButton* lightBtn = nullptr;
    QPushButton* audioBtn = nullptr;
    QPushButton* shapeBtn = nullptr;
    QLabel* speedLbl = nullptr;
    QLabel* pitchSpeedLbl = nullptr;
    QLabel* sunDistLbl = nullptr;
    SpaceAudio audio;
    PrimeFFT fft;
    bool showFFT = true, fftUseGaps = false;
    double fftGain = 1.0;
    QRect rcFftMode, rcSampMinus, rcSampPlus, rcGainMinus, rcGainPlus;

    double yaw = 0.4, pitch = 0.22, zoom = 0.85, spinSpeed = 1.0, pitchSpeed = 0.0;
    double sunYaw = -0.65, sunPitch = 0.35, sunPower = 1.2, sunDist = 1.48;
    bool autoSpin = true, insideView = false, selfLight = false;
    bool showLines = false, showFib = false, showBg = true;
    bool showAlpha = false, showAtom = false, showNumbers = true;
    bool forceNumbers = false;
    int shapeMode = 0;
    bool dragging = false;
    QPoint lastPos;

    QOpenGLBuffer vboBg{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer vboPrime{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer vboFib{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer vboAlpha{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer vboAtom{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer vboPing{QOpenGLBuffer::VertexBuffer};
    std::vector<GpuVtx> pingVerts;

    int cntBg = 0, cntPrime = 0, cntFib = 0, cntAlpha = 0, cntAtom = 0;
    bool glReady = false, dirtyBuffers = true;

    SphereCanvas(QWidget* parent = nullptr) : QOpenGLWidget(parent) {
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]() {
            if (autoSpin) { yaw += 0.004 * spinSpeed; pitch += 0.004 * pitchSpeed; }
            stepAudioScan();
            update();
        });
        timer->start(7); // 144 FPS na RX 9060 XT
    }

    void rebuild(const QString& expr, int customCount = -1) {
        currentExpr = expr;
        if (customCount > 0) targetPrimes = std::max(5, std::min(3000000, customCount));
        bool ok = true;
        std::string lbl;
        pts = buildSphere(targetPrimes, expr.toStdString(), ok, lbl);
        specialIndices.clear();
        for (size_t i = 0; i < pts.size(); ++i) {
            if (pts.at(i).prime || pts.at(i).fib || pts.at(i).alpha137 || pts.at(i).atomMagic) {
                specialIndices.push_back(i);
            }
        }
        inBeamPrev.assign(specialIndices.size(), 0);
        dirtyBuffers = true;
        if (statusLbl) {
            statusLbl->setStyleSheet(ok ? "color: #4ade80;" : "color: #f87171;");
            statusLbl->setText(QString("Liczb \"1\": %1 (do %2) | %3")
                               .arg(targetPrimes).arg(pts.size()).arg(QString::fromStdString(lbl)));
        }
        update();
    }

    void nextShape() {
        shapeMode = (shapeMode + 1) % 4;
        dirtyBuffers = true;
        if (shapeBtn) {
            if (shapeMode == 0) shapeBtn->setText("(B) Bryła: Kula");
            else if (shapeMode == 1) shapeBtn->setText("(B) Bryła: Sześcian");
            else if (shapeMode == 2) shapeBtn->setText("(B) Bryła: Piramida 3D");
            else shapeBtn->setText("(B) Bryła: Torus");
        }
        update();
    }
    void setPitchSpeed(double s) {
        pitchSpeed = std::max(-10.0, std::min(10.0, std::round(s * 20.0) / 20.0));
        autoSpin = true;
        if (pitchSpeedLbl) pitchSpeedLbl->setText(QString("Oś X (Pitch): %1x").arg(pitchSpeed, 0, 'f', 2));
    }
    void setSunDist(double d) {
        sunDist = std::max(1.00, std::min(3.50, std::round(d * 100.0) / 100.0));
        if (sunDistLbl) sunDistLbl->setText(QString("Słońce: %1").arg(sunDist, 0, 'f', 2));
    }
    void setSpinSpeed(double s) {
        spinSpeed = std::max(-10.0, std::min(10.0, std::round(s * 20.0) / 20.0));
        autoSpin = true;
        if (speedLbl) speedLbl->setText(QString("Oś Y (Yaw): %1x").arg(spinSpeed, 0, 'f', 2));
    }
    void toggleAudio() {
        bool next = !audio.enabled.load();
        audio.enabled.store(next);
        if (next) {
            audio.triggerRawFreq(440.0, 0.25, 0.9995, 1);
            audio.triggerRawFreq(659.25, 0.22, 0.9995, 2);
        }
        if (audioBtn) {
            audioBtn->setText(next ? "(M) Dźwięk: WŁ." : "(M) Dźwięk: WYŁ.");
            audioBtn->setStyleSheet(next
                ? "background: #065f46; color: #6ee7b7; border: 1px solid #10b981; border-radius: 5px; padding: 4px 7px; font-weight: bold;"
                : "background: #1e293b; color: #94a3b8; border: 1px solid #334155; border-radius: 5px; padding: 4px 7px;");
        }
    }

protected:
    void initializeGL() override {
        initializeOpenGLFunctions();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_POINT_SMOOTH);
        glEnable(GL_LINE_SMOOTH);
        glEnable(GL_COLOR_MATERIAL);
        glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
        glEnable(GL_NORMALIZE);

        vboBg.create(); vboPrime.create(); vboFib.create();
        vboAlpha.create(); vboAtom.create(); vboPing.create();
        glReady = true;
    }

    void mapPoint(double sx, double sy, double sz, float& ox, float& oy, float& oz) {
        if (shapeMode == 0) { ox = (float)sx; oy = (float)sy; oz = (float)sz; return; }
        if (shapeMode == 1) {
            double m = std::max({std::abs(sx), std::abs(sy), std::abs(sz), 1e-9});
            ox = (float)((sx / m) * 0.78); oy = (float)((sy / m) * 0.78); oz = (float)((sz / m) * 0.78);
        } else if (shapeMode == 2) {
            double t = (1.0 - sy) * 0.5;
            double ang = std::atan2(sz, sx);
            double sec = 2.0943951;
            double loc = std::fmod(ang + 3.14159265, sec) - sec * 0.5;
            double r = t * (0.5 / std::max(0.25, std::cos(loc))) * 1.15;
            ox = (float)(std::cos(ang) * r); oz = (float)(std::sin(ang) * r); oy = (float)(0.85 - t * 1.65);
        } else {
            double u = std::atan2(sz, sx);
            double v = std::asin(std::max(-1.0, std::min(1.0, sy))) * 2.0;
            double tube = 0.72 + 0.34 * std::cos(v);
            ox = (float)(tube * std::cos(u)); oz = (float)(tube * std::sin(u)); oy = (float)(0.34 * std::sin(v));
        }
    }

    void uploadBuffers() {
        if (!glReady || !dirtyBuffers) return;
        std::vector<GpuVtx> bBg, bPrime, bFib, bAlpha, bAtom;
        size_t bgStep = std::max((size_t)1, pts.size() / 120000);

        for (size_t i = 0; i < pts.size(); ++i) {
            const auto& pt = pts.at(i);
            float fx, fy, fz;
            mapPoint(pt.x, pt.y, pt.z, fx, fy, fz);
            float nx = (float)pt.x, ny = (float)pt.y, nz = (float)pt.z;

            if (pt.prime) {
                bPrime.push_back({fx, fy, fz, nx, ny, nz, 0.96f, 0.28f, 0.28f, 0.95f});
            } else if (i % bgStep == 0) {
                bBg.push_back({fx, fy, fz, nx, ny, nz, 0.23f, 0.51f, 0.96f, 0.55f});
            }
            if (pt.fib) bFib.push_back({fx, fy, fz, nx, ny, nz, 0.98f, 0.80f, 0.08f, 1.0f});
            if (pt.alpha137) bAlpha.push_back({fx, fy, fz, nx, ny, nz, 0.29f, 0.87f, 0.50f, 0.95f});
            if (pt.atomMagic) bAtom.push_back({fx, fy, fz, nx, ny, nz, 0.75f, 0.52f, 0.99f, 0.98f});
        }

        auto put = [](QOpenGLBuffer& buf, const std::vector<GpuVtx>& vec, int& cnt) {
            cnt = (int)vec.size();
            buf.bind();
            buf.allocate(vec.empty() ? nullptr : vec.data(), cnt * (int)sizeof(GpuVtx));
            buf.release();
        };
        put(vboBg, bBg, cntBg);
        put(vboPrime, bPrime, cntPrime);
        put(vboFib, bFib, cntFib);
        put(vboAlpha, bAlpha, cntAlpha);
        put(vboAtom, bAtom, cntAtom);
        dirtyBuffers = false;
    }

    void drawVbo(QOpenGLBuffer& buf, int count, GLenum mode, float size, float r, float g, float b, float a) {
        if (count <= 0) return;
        if (mode == GL_POINTS) glPointSize(size);
        else glLineWidth(size);
        glColor4f(r, g, b, a);
        buf.bind();
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glVertexPointer(3, GL_FLOAT, sizeof(GpuVtx), (void*)0);
        glNormalPointer(GL_FLOAT, sizeof(GpuVtx), (void*)(3 * sizeof(float)));
        glDrawArrays(mode, 0, count);
        glDisableClientState(GL_NORMAL_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        buf.release();
    }

    void paintGL() override {
        uploadBuffers();
        glViewport(0, 0, width(), height());
        glClearColor(0.012f, 0.020f, 0.031f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        double aspect = (double)width() / std::max(1, height());
        double fovY = 48.0 / zoom;
        double top = std::tan(fovY * 3.14159265358979323846 / 360.0) * 0.05;
        glFrustum(-top * aspect, top * aspect, -top, top, 0.05, 20.0);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        if (!insideView) glTranslatef(0.0f, 0.0f, -2.45f);

        double scp = std::cos(sunPitch);
        float sxD = (float)(std::cos(sunYaw) * scp), syD = (float)std::sin(sunPitch), szD = (float)(std::sin(sunYaw) * scp);

        // Rysujemy Słońce przed obrotem bryły (świeci ze stałego punktu przestrzeni)
        glDisable(GL_LIGHTING);
        if (!selfLight && (insideView || szD <= 0.35f)) {
            glPointSize((float)(28.0 + 8.0 * sunPower));
            glBegin(GL_POINTS);
            glColor4f(1.0f, 0.90f, 0.35f, 0.35f);
            glVertex3f(sxD * (float)sunDist, syD * (float)sunDist, szD * (float)sunDist);
            glEnd();
            glPointSize((float)(13.0 + 3.0 * sunPower));
            glBegin(GL_POINTS);
            glColor4f(1.0f, 0.98f, 0.80f, 1.0f);
            glVertex3f(sxD * (float)sunDist, syD * (float)sunDist, szD * (float)sunDist);
            glEnd();
        }

        // Sprzętowe oświetlenie kierunkowe GPU (RX 9060 XT)
        glEnable(GL_LIGHTING);
        glEnable(GL_LIGHT0);
        if (selfLight) {
            float amb[] = {(float)(0.85 * sunPower), (float)(0.85 * sunPower), (float)(0.85 * sunPower), 1.0f};
            float dif[] = {0.15f, 0.15f, 0.15f, 1.0f};
            glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
            glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        } else {
            float pos[] = {sxD, syD, szD, 0.0f};
            float amb[] = {0.14f, 0.14f, 0.18f, 1.0f};
            float dif[] = {(float)(1.15 * sunPower), (float)(1.12 * sunPower), (float)(1.05 * sunPower), 1.0f};
            glLightfv(GL_LIGHT0, GL_POSITION, pos);
            glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
            glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        }

        // Sprzętowy obrót bryły bezpośrednio na GPU
        glRotatef((float)(pitch * 57.2957795), 1.0f, 0.0f, 0.0f);
        glRotatef((float)(yaw * 57.2957795), 0.0f, 1.0f, 0.0f);

        float pSz = targetPrimes <= 1000 ? 4.8f : (targetPrimes <= 15000 ? 3.2f : (targetPrimes <= 90000 ? 2.1f : 1.5f));
        float lineAlpha = targetPrimes <= 1000 ? 0.45f : (targetPrimes <= 15000 ? 0.28f : 0.14f);

        bool numActive = forceNumbers || (showNumbers && targetPrimes <= 1500);
        if (showBg) drawVbo(vboBg, cntBg, GL_POINTS, 1.5f, 0.23f, 0.51f, 0.96f, numActive ? 0.18f : 0.48f);
        if (showLines && cntPrime > 1) drawVbo(vboPrime, cntPrime, GL_LINE_STRIP, 1.0f, 0.22f, 0.74f, 0.97f, lineAlpha);
        if (!numActive) {
            drawVbo(vboPrime, cntPrime, GL_POINTS, pSz, 0.96f, 0.27f, 0.27f, 0.95f);
        } else {
            // Przy włączonym widoku liczb przy dużej gęstości rysujemy tylko max ~1200 subtelnych kropek, żeby nie zasłaniały cyfr!
            int stridePts = std::max(1, cntPrime / 1200);
            if (cntPrime > 0) {
                glPointSize(2.0f);
                glColor4f(0.96f, 0.27f, 0.27f, 0.28f);
                vboPrime.bind();
                glEnableClientState(GL_VERTEX_ARRAY);
                glEnableClientState(GL_NORMAL_ARRAY);
                glVertexPointer(3, GL_FLOAT, stridePts * (int)sizeof(GpuVtx), (void*)0);
                glNormalPointer(GL_FLOAT, stridePts * (int)sizeof(GpuVtx), (void*)(3 * sizeof(float)));
                glDrawArrays(GL_POINTS, 0, cntPrime / stridePts);
                glDisableClientState(GL_NORMAL_ARRAY);
                glDisableClientState(GL_VERTEX_ARRAY);
                vboPrime.release();
            }
        }

        if (showAlpha && cntAlpha > 0) {
            drawVbo(vboAlpha, cntAlpha, GL_LINE_STRIP, 1.7f, 0.13f, 0.77f, 0.37f, 0.82f);
            drawVbo(vboAlpha, cntAlpha, GL_POINTS, 4.2f, 0.29f, 0.87f, 0.50f, 0.98f);
        }
        if (showAtom && cntAtom > 0) {
            drawVbo(vboAtom, cntAtom, GL_LINE_STRIP, 1.9f, 0.75f, 0.52f, 0.99f, 0.85f);
            drawVbo(vboAtom, cntAtom, GL_POINTS, 5.4f, 0.82f, 0.58f, 1.0f, 1.0f);
        }
        if (showFib && cntFib > 0) {
            drawVbo(vboFib, cntFib, GL_LINE_STRIP, 2.2f, 0.98f, 0.80f, 0.08f, 0.90f);
            drawVbo(vboFib, cntFib, GL_POINTS, 6.2f, 0.99f, 0.85f, 0.15f, 1.0f);
        }
        if (!pingVerts.empty()) {
            glDisable(GL_LIGHTING);
            vboPing.bind();
            vboPing.allocate(pingVerts.data(), (int)(pingVerts.size() * sizeof(GpuVtx)));
            vboPing.release();
            drawVbo(vboPing, (int)pingVerts.size(), GL_POINTS, 9.5f, 1.0f, 0.92f, 0.35f, 1.0f);
            drawVbo(vboPing, (int)pingVerts.size(), GL_POINTS, 4.5f, 1.0f, 1.0f, 1.0f, 1.0f);
        }

        glDisable(GL_LIGHTING);
        QPainter p(this);
        if (showFFT) {
            int boxW = 430, boxH = 276;
            int bx = 14, by = height() - boxH - 14;
            p.fillRect(bx, by, boxW, boxH, QColor(8, 12, 20, 215));
            p.setPen(QPen(QColor(56, 189, 248, 170), 1.0));
            p.drawRect(bx, by, boxW, boxH);

            // Gorny pasek narzedziowy panelu FFT
            p.fillRect(bx + 1, by + 1, boxW - 2, 24, QColor(15, 23, 42, 230));
            p.setFont(QFont("monospace", 8, QFont::Bold));

            rcFftMode = QRect(bx + 6, by + 3, 152, 19);
            p.setPen(QColor(56, 189, 248));
            p.drawText(rcFftMode, Qt::AlignVCenter | Qt::AlignLeft, fftUseGaps ? "FFT: PRZERWY (G)" : "FFT: LICZBY (G)");

            auto drawMiniBtn = [&](const QRect& r, const QString& txt, const QColor& col) {
                p.fillRect(r, QColor(30, 41, 59, 235));
                p.setPen(QPen(col, 1.0));
                p.drawRect(r);
                p.drawText(r, Qt::AlignCenter, txt);
            };

            // Kontrolka [-][N][+] dla liczby probek FFT
            rcSampMinus = QRect(bx + 162, by + 4, 18, 17);
            rcSampPlus  = QRect(bx + 236, by + 4, 18, 17);
            drawMiniBtn(rcSampMinus, "-", QColor(110, 231, 183));
            p.setPen(QColor(110, 231, 183));
            p.drawText(QRect(bx + 181, by + 4, 54, 17), Qt::AlignCenter, QString("N:%1").arg(fft.N));
            drawMiniBtn(rcSampPlus, "+", QColor(110, 231, 183));

            // Kontrolka [-][Skala][+] dla wysokosci wykresu
            rcGainMinus = QRect(bx + 266, by + 4, 18, 17);
            rcGainPlus  = QRect(bx + 344, by + 4, 18, 17);
            drawMiniBtn(rcGainMinus, "-", QColor(250, 204, 21));
            p.setPen(QColor(250, 204, 21));
            p.drawText(QRect(bx + 285, by + 4, 58, 17), Qt::AlignCenter, QString("H:%1x").arg(fftGain, 0, 'f', 2));
            drawMiniBtn(rcGainPlus, "+", QColor(250, 204, 21));

            p.setPen(QColor(148, 163, 184));
            p.drawText(QRect(bx + 368, by + 4, 56, 17), Qt::AlignRight | Qt::AlignVCenter, "(F) Ukryj");

            // Siatka pomiarowa (25%, 50%, 75%)
            int plotTop = by + 30;
            int plotBot = by + boxH - 8;
            int plotH = plotBot - plotTop;
            p.setPen(QPen(QColor(51, 65, 85, 110), 1.0, Qt::DotLine));
            for (int g = 1; g <= 3; ++g) {
                int gy = plotBot - (plotH * g) / 4;
                p.drawLine(bx + 8, gy, bx + boxW - 8, gy);
            }

            // Slupki widma z linia szczytu
            double barW = (double)(boxW - 16) / 63.0;
            for (int k = 1; k < 64; ++k) {
                float scaled = std::min(1.0f, (float)(fft.spectrum[k] * fftGain));
                int bh = (int)(scaled * plotH);
                int xPos = bx + 8 + (int)((k - 1) * barW);
                int wBar = std::max(2, (int)barW - 1);
                QColor col = scaled > 0.85f ? QColor(248, 113, 113, 240)
                           : (scaled > 0.55f ? QColor(250, 204, 21, 235) : QColor(56, 189, 248, 205));
                if (bh > 0) {
                    p.fillRect(xPos, plotBot - bh, wBar, bh, col);
                    p.fillRect(xPos, plotBot - bh - 2, wBar, 2, QColor(255, 255, 255, 220));
                }
            }
        }
        if (numActive && !specialIndices.empty()) {
            // Siatka zajetosci ekranu (spatial grid), aby przy 150 000+ liczbach nie nakladac napisow i utrzymac 144 FPS!
            int cellW = 36, cellH = 16;
            int cols = std::max(1, width() / cellW + 2);
            int rows = std::max(1, height() / cellH + 2);
            std::vector<uint8_t> occ(cols * rows, 0);
            int drawnCount = 0;
            size_t stepIdx = specialIndices.size() > 30000 ? (specialIndices.size() / 25000) : 1;
            p.setRenderHint(QPainter::TextAntialiasing, true);
            int fontSize = targetPrimes <= 200 ? 11 : (targetPrimes <= 600 ? 9 : 8);
            QFont f("monospace", fontSize, QFont::Bold);
            p.setFont(f);

            double cy = std::cos(yaw), sy = std::sin(yaw);
            double cp = std::cos(pitch), sp = std::sin(pitch);
            double fovRad = (48.0 / zoom) * 3.14159265358979323846 / 180.0;
            double focal = (height() * 0.5) / std::tan(fovRad * 0.5);
            double camZ = insideView ? 0.0 : 2.45;
            double tSun = std::max(0.0, std::min(1.0, (sunDist - 1.00) / 2.50)); double beamThresh = 0.99992 * (1.0 - tSun * tSun);

            for (size_t idx : specialIndices) {
                const auto& pt = pts.at(idx);
                bool vis = pt.prime || (pt.fib && showFib) || (pt.alpha137 && showAlpha) || (pt.atomMagic && showAtom);
                if (!vis) continue;
                float fx, fy, fz;
                mapPoint(pt.x, pt.y, pt.z, fx, fy, fz);

                double x1 = fx * cy + fz * sy;
                double z1 = -fx * sy + fz * cy;
                double y2 = fy * cp - z1 * sp;
                double z2 = fy * sp + z1 * cp;

                // W widoku zewnetrznym pokazujemy liczby na przedniej polkuli, zeby nie nakladaly sie z tylem
                if (insideView ? (z2 > 0.0) : (z2 < 0.0)) continue;
                double depth = camZ - z2;
                if (depth <= 0.12) continue;

                double sx = width() * 0.5 + (x1 / depth) * focal;
                double sy_scr = height() * 0.5 - (y2 / depth) * focal;
                if (sx < -30 || sx > width() + 30 || sy_scr < -20 || sy_scr > height() + 20) continue;

                double sunDot = x1 * sxD + y2 * syD + z2 * szD;
                bool inBeam = (sunDot > beamThresh);
                double light = (selfLight || insideView) ? 0.95 : (sunDot > 0.0 ? 0.45 + 0.55 * sunDot : 0.25);
                int alpha = std::min(255, std::max(45, (int)(light * 255)));

                if (inBeam) p.setPen(QColor(255, 245, 150, 255));
                else if (pt.fib && showFib) p.setPen(QColor(250, 204, 21, alpha));
                else if (pt.alpha137 && showAlpha) p.setPen(QColor(74, 222, 128, alpha));
                else if (pt.atomMagic && showAtom) p.setPen(QColor(192, 132, 252, alpha));
                else p.setPen(QColor(255, 95, 95, alpha));

                int gx = std::max(0, std::min(cols - 1, (int)(sx / cellW)));
                int gy = std::max(0, std::min(rows - 1, (int)(sy_scr / cellH)));
                if (occ[gy * cols + gx]) continue;
                occ[gy * cols + gx] = 1;
                p.drawText(QPointF(sx - 10.0, sy_scr + 4.0), QString::number(pt.val));
                ++drawnCount;
            }
        }
        p.end();
    }

    void stepAudioScan() {
        if (specialIndices.empty()) { pingVerts.clear(); return; }
        double cy = std::cos(yaw), sy = std::sin(yaw);
        double cp = std::cos(pitch), sp = std::sin(pitch);
        double scp = std::cos(sunPitch);
        double sxD = std::cos(sunYaw) * scp, syD = std::sin(sunPitch), szD = std::sin(sunYaw) * scp;
        double tSun = std::max(0.0, std::min(1.0, (sunDist - 1.00) / 2.50)); double beamThresh = 0.99992 * (1.0 - tSun * tSun);
        int triggers = 0;
        pingVerts.clear();

        for (size_t k = 0; k < specialIndices.size(); ++k) {
            const auto& pt = pts.at(specialIndices.at(k));
            float fx, fy, fz;
            mapPoint(pt.x, pt.y, pt.z, fx, fy, fz);
            double x1 = fx * cy + fz * sy;
            double z1 = -fx * sy + fz * cy;
            double y2 = fy * cp - z1 * sp;
            double z2 = fy * sp + z1 * cp;
            double sunDot = x1 * sxD + y2 * syD + z2 * szD;
            if (sunDot > beamThresh) {
                if (pingVerts.size() < 150000) {
                    pingVerts.push_back({fx, fy, fz, 0.0f, 0.0f, 1.0f, 1.0f, 0.92f, 0.35f, 1.0f});
                }
                if (!inBeamPrev.at(k)) {
                    inBeamPrev.at(k) = 1;
                    fft.pushValue(fftUseGaps ? (double)(pt.gap > 0 ? pt.gap : 2) : (double)pt.val);
                    triggers++;
                    if (triggers == 1) {
                        int vType = pt.fib ? 1 : ((pt.alpha137 || pt.atomMagic) ? 2 : 0);
                        audio.trigger(pt.y, vType, pt.gap > 0 ? pt.gap : 6);
                    }
                }
            } else {
                inBeamPrev.at(k) = 0;
            }
        }
        if (triggers > 0) {
            fft.compute();
            for (int b = 1; b < 64; ++b) audio.fftBins[b].store(fft.spectrum[b], std::memory_order_relaxed);
        }
    }

    void mousePressEvent(QMouseEvent* e) override {
        setFocus();
        if (e->button() == Qt::LeftButton) {
            if (showFFT) {
                QPoint pt = e->pos();
                if (rcFftMode.contains(pt)) { fftUseGaps = !fftUseGaps; update(); return; }
                if (rcSampMinus.contains(pt)) { fft.prevSize(); update(); return; }
                if (rcSampPlus.contains(pt))  { fft.nextSize(); update(); return; }
                if (rcGainMinus.contains(pt)) { fftGain = std::max(0.25, std::round((fftGain - 0.25) * 100.0) / 100.0); update(); return; }
                if (rcGainPlus.contains(pt))  { fftGain = std::min(4.00, std::round((fftGain + 0.25) * 100.0) / 100.0); update(); return; }
            }
            dragging = true; autoSpin = false; lastPos = e->pos();
        }
    }
    void mouseReleaseEvent(QMouseEvent*) override { dragging = false; }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (!dragging) return;
        yaw += (e->pos().x() - lastPos.x()) * 0.005;
        pitch = std::max(-1.5707963, std::min(1.5707963, pitch + (e->pos().y() - lastPos.y()) * 0.005));
        lastPos = e->pos();
        update();
    }
    void wheelEvent(QWheelEvent* e) override {
        zoom *= (e->angleDelta().y() > 0) ? 1.12 : 0.89;
        zoom = std::max(0.3, std::min(4.5, zoom));
        update();
    }
    void keyPressEvent(QKeyEvent* e) override {
        int k = e->key();
        if (k == Qt::Key_Space) autoSpin = !autoSpin;
        else if (k == Qt::Key_1) showLines = !showLines;
        else if (k == Qt::Key_2) showFib = !showFib;
        else if (k == Qt::Key_3) showBg = !showBg;
        else if (k == Qt::Key_4) showAlpha = !showAlpha;
        else if (k == Qt::Key_5) showAtom = !showAtom;
        else if (k == Qt::Key_V) insideView = !insideView;
        else if (k == Qt::Key_T) {
            bool currentlyOn = forceNumbers || (showNumbers && targetPrimes <= 1500);
            if (currentlyOn) { showNumbers = false; forceNumbers = false; }
            else { showNumbers = true; forceNumbers = true; }
        }
        else if (k == Qt::Key_F) showFFT = !showFFT;
        else if (k == Qt::Key_H) { if (e->modifiers() & Qt::ShiftModifier) fft.prevSize(); else fft.nextSize(); }
        else if (k == Qt::Key_Comma) fftGain = std::max(0.25, std::round((fftGain - 0.25) * 100.0) / 100.0);
        else if (k == Qt::Key_Period) fftGain = std::min(4.00, std::round((fftGain + 0.25) * 100.0) / 100.0);
        else if (k == Qt::Key_G) fftUseGaps = !fftUseGaps;
        else if (k == Qt::Key_K) { bool fm = !audio.fftMode.load(); audio.fftMode.store(fm); if (statusLbl) statusLbl->setText(fm ? "Audio: SYNTEZA Z WIDMA FFT" : "Audio: NUTY PRZERW (C1-C7)"); }
        else if (k == Qt::Key_B) nextShape();
        else if (k == Qt::Key_M) toggleAudio();
        else if (k == Qt::Key_0) pitch = 0.0;
        else if (k == Qt::Key_9) pitch = 1.5707963;
        else if (k == Qt::Key_8) pitch = -1.5707963;
        else if (k == Qt::Key_L) {
            selfLight = !selfLight;
            if (lightBtn) lightBtn->setText(selfLight ? "(L) Światło: Własne" : "(L) Światło: Słońce");
        }
        else if (k == Qt::Key_N) {
            scaleIdx = (scaleIdx + 1) % (int)scales.size();
            int nextVal = scales.at(scaleIdx);
            if (countEdit) countEdit->setText(QString::number(nextVal));
            rebuild(currentExpr, nextVal);
        }
        else if (k == Qt::Key_BracketRight) setSpinSpeed(spinSpeed + 0.25);
        else if (k == Qt::Key_BracketLeft) setSpinSpeed(spinSpeed - 0.25);
        else if (k == Qt::Key_Semicolon) setPitchSpeed(pitchSpeed - 0.25);
        else if (k == Qt::Key_Apostrophe) setPitchSpeed(pitchSpeed + 0.25);
        else if (k == Qt::Key_Backspace || k == Qt::Key_Backslash) setSpinSpeed(1.0);
        else if (k == Qt::Key_PageUp) setSunDist(sunDist - 0.02);
        else if (k == Qt::Key_PageDown) setSunDist(sunDist + 0.02);
        else if (k == Qt::Key_Plus || k == Qt::Key_Equal) sunPower = std::min(2.6, sunPower + 0.15);
        else if (k == Qt::Key_Minus || k == Qt::Key_Underscore) sunPower = std::max(0.3, sunPower - 0.15);
        else if (k == Qt::Key_Left) sunYaw -= 0.04;
        else if (k == Qt::Key_Right) sunYaw += 0.04;
        else if (k == Qt::Key_Up) sunPitch = std::min(1.4, sunPitch + 0.04);
        else if (k == Qt::Key_Down) sunPitch = std::max(-1.4, sunPitch - 0.04);
        update();
    }
};
