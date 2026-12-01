#include <QApplication>
#include <QSurfaceFormat>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include "gpu_view.hpp"

int main(int argc, char** argv) {
    QSurfaceFormat fmt;
    fmt.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    QWidget win;
    win.setWindowTitle("Planetarium 3D OG — Natywny Silnik OpenGL VBO + PipeWire RT-DSP");
    win.resize(1380, 860);
    win.setStyleSheet("background-color: #030508; color: #e2e8f0; font-family: monospace;");

    auto* vbox = new QVBoxLayout(&win);
    vbox->setContentsMargins(0, 0, 0, 0);
    vbox->setSpacing(0);

    auto* bar = new QWidget();
    bar->setStyleSheet("background-color: #0b101b; border-bottom: 1px solid #1e293b; padding: 4px;");
    auto* barRows = new QVBoxLayout(bar);
    barRows->setContentsMargins(4, 2, 4, 2);
    barRows->setSpacing(4);

    // LINIA 1: Ilosc liczb "1", wzor, stale matematyczne i status GPU
    auto* row1 = new QHBoxLayout();
    row1->setSpacing(6);

    auto* lblCount = new QLabel("Ilość liczb \"1\":");
    lblCount->setStyleSheet("color: #ef4444; font-weight: bold;");
    row1->addWidget(lblCount);

    auto* countEdit = new QLineEdit("1000");
    countEdit->setStyleSheet("background: #0f172a; color: #f87171; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px; min-width: 96px; max-width: 115px; font-weight: bold;");
    row1->addWidget(countEdit);

    auto* lbl = new QLabel(" Wzór: f(p) = p");
    lbl->setStyleSheet("color: #94a3b8; font-weight: bold;");
    row1->addWidget(lbl);

    auto* edit = new QLineEdit();
    edit->setPlaceholderText("np. * 3.141, * alpha, * pierwiastek(3)");
    edit->setStyleSheet("background: #0f172a; color: #38bdf8; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px; min-width: 210px;");
    row1->addWidget(edit);

    auto* canvas = new SphereCanvas();
    canvas->countEdit = countEdit;

    QObject::connect(countEdit, &QLineEdit::returnPressed, [canvas, edit, countEdit]() {
        bool ok = false;
        int val = countEdit->text().toInt(&ok);
        if (ok && val >= 5) { canvas->rebuild(edit->text(), val); canvas->setFocus(); }
    });

    auto addBtn = [&](const QString& text, const QString& expr) {
        auto* b = new QPushButton(text);
        b->setStyleSheet("background: #1e293b; color: #e2e8f0; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
        QObject::connect(b, &QPushButton::clicked, [edit, canvas, expr]() {
            edit->setText(expr); canvas->rebuild(expr); canvas->setFocus();
        });
        row1->addWidget(b);
    };

    addBtn("Czyste p", "");
    addBtn("* 3.141", "* 3.141");
    addBtn("* pi", "* pi");
    addBtn("* alpha", "* alpha");
    addBtn("* √2", "* pierwiastek(2)");
    addBtn("* √3", "* pierwiastek(3)");

    auto* st = new QLabel();
    st->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    st->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row1->addWidget(st);
    canvas->statusLbl = st;

    // LINIA 2: Swiatlo, Bryla, Dzwiek oraz niezalezne osie obrotu Y/X i odleglosc Slonca
    auto* row2 = new QHBoxLayout();
    row2->setSpacing(6);

    auto* btnL = new QPushButton("(L) Światło: Słońce");
    btnL->setMinimumWidth(155);
    btnL->setStyleSheet("background: #1e293b; color: #fde047; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    canvas->lightBtn = btnL;
    QObject::connect(btnL, &QPushButton::clicked, [canvas, btnL]() {
        canvas->selfLight = !canvas->selfLight;
        btnL->setText(canvas->selfLight ? "(L) Światło: Własne" : "(L) Światło: Słońce");
        canvas->update(); canvas->setFocus();
    });
    row2->addWidget(btnL);

    auto* btnB = new QPushButton("(B) Bryła: Kula");
    btnB->setMinimumWidth(175);
    btnB->setStyleSheet("background: #1e293b; color: #38bdf8; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    canvas->shapeBtn = btnB;
    QObject::connect(btnB, &QPushButton::clicked, [canvas]() { canvas->nextShape(); canvas->setFocus(); });
    row2->addWidget(btnB);

    auto* btnM = new QPushButton("(M) Dźwięk: WYŁ.");
    btnM->setMinimumWidth(140);
    btnM->setStyleSheet("background: #1e293b; color: #94a3b8; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    canvas->audioBtn = btnM;
    QObject::connect(btnM, &QPushButton::clicked, [canvas]() { canvas->toggleAudio(); canvas->setFocus(); });
    row2->addWidget(btnM);

    row2->addSpacing(10);

    auto* btnSpDown = new QPushButton("-");
    btnSpDown->setStyleSheet("background: #1e293b; color: #38bdf8; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    QObject::connect(btnSpDown, &QPushButton::clicked, [canvas]() { canvas->setSpinSpeed(canvas->spinSpeed - 0.25); canvas->setFocus(); });
    row2->addWidget(btnSpDown);

    auto* spLbl = new QLabel("Oś Y (Yaw): 1.00x");
    spLbl->setStyleSheet("color: #38bdf8; font-size: 11px; font-weight: bold;");
    canvas->speedLbl = spLbl;
    row2->addWidget(spLbl);

    auto* btnSpUp = new QPushButton("+");
    btnSpUp->setStyleSheet("background: #1e293b; color: #38bdf8; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    QObject::connect(btnSpUp, &QPushButton::clicked, [canvas]() { canvas->setSpinSpeed(canvas->spinSpeed + 0.25); canvas->setFocus(); });
    row2->addWidget(btnSpUp);

    row2->addSpacing(10);

    auto* btnPitchDown = new QPushButton("-");
    btnPitchDown->setStyleSheet("background: #1e293b; color: #c084fc; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    QObject::connect(btnPitchDown, &QPushButton::clicked, [canvas]() { canvas->setPitchSpeed(canvas->pitchSpeed - 0.25); canvas->setFocus(); });
    row2->addWidget(btnPitchDown);

    auto* pSpLbl = new QLabel("Oś X (Pitch): 0.00x");
    pSpLbl->setStyleSheet("color: #c084fc; font-size: 11px; font-weight: bold;");
    canvas->pitchSpeedLbl = pSpLbl;
    row2->addWidget(pSpLbl);

    auto* btnPitchUp = new QPushButton("+");
    btnPitchUp->setStyleSheet("background: #1e293b; color: #c084fc; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    QObject::connect(btnPitchUp, &QPushButton::clicked, [canvas]() { canvas->setPitchSpeed(canvas->pitchSpeed + 0.25); canvas->setFocus(); });
    row2->addWidget(btnPitchUp);

    row2->addSpacing(10);

    auto* btnSunNear = new QPushButton("-");
    btnSunNear->setStyleSheet("background: #1e293b; color: #fde047; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    QObject::connect(btnSunNear, &QPushButton::clicked, [canvas]() { canvas->setSunDist(canvas->sunDist - 0.02); canvas->setFocus(); });
    row2->addWidget(btnSunNear);

    auto* sdLbl = new QLabel("Słońce: 1.48");
    sdLbl->setStyleSheet("color: #fde047; font-size: 11px; font-weight: bold;");
    canvas->sunDistLbl = sdLbl;
    row2->addWidget(sdLbl);

    auto* btnSunFar = new QPushButton("+");
    btnSunFar->setStyleSheet("background: #1e293b; color: #fde047; border: 1px solid #334155; border-radius: 5px; padding: 4px 8px;");
    QObject::connect(btnSunFar, &QPushButton::clicked, [canvas]() { canvas->setSunDist(canvas->sunDist + 0.02); canvas->setFocus(); });
    row2->addWidget(btnSunFar);

    row2->addStretch();

    barRows->addLayout(row1);
    barRows->addLayout(row2);

    QObject::connect(edit, &QLineEdit::textChanged, [canvas](const QString& t) { canvas->rebuild(t); });

    auto* hint = new QLabel(
        "<div style='line-height: 132%;'>"
        "<b style='color:#94a3b8;'>WARSTWY</b><br>"
        "<span style='color:#38bdf8'><b>1</b></span> Linie \"1\"<br>"
        "<span style='color:#facc15'><b>2</b></span> Fibonacci<br>"
        "<span style='color:#60a5fa'><b>3</b></span> Tło<br>"
        "<span style='color:#4ade80'><b>4</b></span> Stała 137<br>"
        "<span style='color:#c084fc'><b>5</b></span> Powłoki 2n²<br>"
        "<b>T</b> Cyfry/Pkt<br><br>"
        "<b style='color:#94a3b8;'>WIDOK</b><br>"
        "<b>8/9/0</b> S/N/Równik<br>"
        "<b>V</b> Kamera<br>"
        "<b>B</b> Bryła<br>"
        "<b>N</b> Gęstość<br>"
        "<b>L</b> Światło<br>"
        "<b>Spacja</b> Pauza<br><br>"
        "<b style='color:#94a3b8;'>FFT / AUDIO</b><br>"
        "<span style='color:#6ee7b7'><b>M</b></span> Audio<br>"
        "<b>F</b> Wykres FFT<br>"
        "<b>H</b> Próbki FFT<br>"
        "<b>, .</b> Skala FFT<br>"
        "<b>G</b> Liczby/Gap<br>"
        "<b>K</b> FFT/Nuty<br><br>"
        "<b style='color:#94a3b8;'>OSIE / SŁOŃCE</b><br>"
        "<span style='color:#38bdf8'><b>[ ]</b></span> Oś Y (Yaw)<br>"
        "<span style='color:#c084fc'><b>; '</b></span> Oś X (Pitch)<br>"
        "<b>Bksp</b> Reset osi<br>"
        "<span style='color:#fde047'><b>PgUp/Dn</b></span> Zasięg<br>"
        "<span style='color:#fde047'><b>Strzałki</b></span> Pozycja<br>"
        "<span style='color:#fde047'><b>+ -</b></span> Moc"
        "</div>"
    );
    hint->setTextFormat(Qt::RichText);
    hint->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    hint->setMinimumWidth(142);
    hint->setMaximumWidth(152);
    hint->setStyleSheet("background-color: #080c14; color: #cbd5e1; padding: 8px 8px; font-size: 10px; border-left: 1px solid #1e293b;");

    auto* contentRow = new QHBoxLayout();
    contentRow->setContentsMargins(0, 0, 0, 0);
    contentRow->setSpacing(0);
    contentRow->addWidget(canvas, 1);
    contentRow->addWidget(hint);

    vbox->addWidget(bar);
    vbox->addLayout(contentRow, 1);

    canvas->rebuild("", 1000);
    win.show();
    canvas->setFocus();
    return app.exec();
}
