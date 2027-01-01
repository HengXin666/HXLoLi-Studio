// 朴素歌词与当前行: KFX 形状的 ASS 还原成一行一句并挂上翻译; 当前行只在下一句开始时醒, 暂停不醒
#include "lyrics/lyric_feed.h"
#include "lyrics/plain_lyrics.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

using namespace hxdl;

namespace {

QString kfx() {
    QString a = QStringLiteral(
        "[Script Info]\nPlayResX: 1920\nPlayResY: 1080\n\n[V4+ Styles]\n"
        "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, "
        "BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, "
        "BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
        "Style: JP,A,80,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,5,0,0,0,1\n"
        "Style: RB,A,30,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,1,0,5,0,0,0,1\n"
        "Style: CN,A,48,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,2,0,0,40,1\n"
        "Style: FX,A,20,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,0,0,7,0,0,0,1\n"
        "\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n");
    // 每个字两层 (描边 + 正文), 入场用 \move 落到终点; 同一位置的拷贝应合成一个字
    const auto chars = [&](const QString &text, double t0, double t1, int y) {
        int x = 700;
        for (const QChar c : text) {
            for (int layer = 0; layer < 2; ++layer)
                a += QStringLiteral("Dialogue: %1,0:00:%2,0:00:%3,JP,ly,0,0,0,,{\\an5\\move(%4,%5,%6,%7)\\bord3}%8\n")
                         .arg(layer)
                         .arg(t0, 5, 'f', 2, QLatin1Char('0'))
                         .arg(t1, 5, 'f', 2, QLatin1Char('0'))
                         .arg(x)
                         .arg(y - 40)
                         .arg(x)
                         .arg(y)
                         .arg(c);
            x += 80;
        }
    };
    chars(QStringLiteral("春日影を"), 1.0, 4.0, 900);
    a += QStringLiteral("Dialogue: 0,0:00:01.00,0:00:04.00,RB,,0,0,0,,{\\an5\\pos(700,845)}はる\n");
    a += QStringLiteral("Dialogue: 0,0:00:01.00,0:00:04.00,CN,,0,0,0,,春日的影子\n");
    chars(QStringLiteral("うたおう"), 5.0, 8.5, 900);
    a += QStringLiteral("Dialogue: 0,0:00:05.00,0:00:08.50,CN,,0,0,0,,歌唱吧\n");
    // 特效层与画图不是歌词
    a += QStringLiteral("Dialogue: 0,0:00:01.00,0:00:08.00,FX,,0,0,0,,{\\p1}m 0 0 l 10 0 10 10\n");
    a += QStringLiteral("Dialogue: 0,0:00:01.00,0:00:08.00,JP,fx:L1,0,0,0,,{\\pos(10,10)}光\n");
    a += QStringLiteral("Dialogue: 0,0:00:02.00,0:00:03.00,JP,,0,0,0,,{\\pos(100,100)}★\n");
    return a;
}

struct FakeClock {
    bool valid = true;
    bool playing = false;
    double rate = 1;
    qint64 baseMs = 0;
    QElapsedTimer since;
    LyricFeed::Clock now() const {
        return {valid, baseMs + (playing && since.isValid() ? qint64(since.elapsed() * rate) : 0), playing, rate};
    }
};

std::vector<PlainLine> threeLines(qint64 gap) {
    return {{0, gap, QStringLiteral("一"), {}},
            {gap, 2 * gap, QStringLiteral("二"), QStringLiteral("two")},
            {2 * gap, 3 * gap, QStringLiteral("三"), {}}};
}

QJsonObject json(const QByteArray &b) {
    return QJsonDocument::fromJson(b).object();
}

} // namespace

class TestPlainLyrics : public QObject {
    Q_OBJECT
private slots:
    void rebuildsLinesFromCharacters() {
        const PlainLyrics r = parsePlainLyrics(kfx());
        QCOMPARE(int(r.lines.size()), 2);
        QCOMPARE(r.lines[0].text, QStringLiteral("春日影を"));
        QCOMPARE(r.lines[0].translation, QStringLiteral("春日的影子"));
        QCOMPARE(r.lines[0].startMs, 1000);
        QCOMPARE(r.lines[0].endMs, 4000);
        QCOMPARE(r.lines[1].text, QStringLiteral("うたおう"));
        QCOMPARE(r.lines[1].translation, QStringLiteral("歌唱吧"));
        QCOMPARE(r.rubyCount, 1);
    }

    void currentLineIsTheLastStarted() {
        const auto lines = threeLines(1000);
        QCOMPARE(currentLineIndex(lines, -5), -1);
        QCOMPARE(currentLineIndex(lines, 0), 0);
        QCOMPARE(currentLineIndex(lines, 1999), 1);
        QCOMPARE(currentLineIndex(lines, 99999), 2);
        QCOMPARE(currentLineIndex({}, 10), -1);
    }

    void snapshotNamesTheNeighbours() {
        FakeClock c;
        c.baseMs = 1500;
        LyricFeed feed([&] { return c.now(); });
        QCOMPARE(feed.snapshot(), QByteArray("{}"));
        QSignalSpy spy(&feed, &LyricFeed::changed);
        feed.setLyrics(QStringLiteral("春日影"), threeLines(1000));
        QCOMPARE(spy.count(), 1);
        const QJsonObject o = json(feed.snapshot());
        QCOMPARE(o.value("title").toString(), QStringLiteral("春日影"));
        QCOMPARE(o.value("prev").toString(), QStringLiteral("一"));
        QCOMPARE(o.value("line").toString(), QStringLiteral("二"));
        QCOMPARE(o.value("next").toString(), QStringLiteral("三"));
        QCOMPARE(o.value("translation").toString(), QStringLiteral("two"));
        feed.setLyrics(QStringLiteral("春日影"), threeLines(1000)); // same lyrics again: no event
        QCOMPARE(spy.count(), 1);
        feed.clear();
        QCOMPARE(spy.count(), 2);
        QCOMPARE(feed.snapshot(), QByteArray("{}"));
    }

    // paused: no timer at all; playing: one wake at the next line's start, scaled by the rate
    void wakesOnlyAtTheNextLine() {
        FakeClock c;
        c.baseMs = 200;
        LyricFeed feed([&] { return c.now(); });
        feed.setLyrics(QStringLiteral("x"), threeLines(1000));
        QCOMPARE(feed.index(), 0);
        QCOMPARE(feed.wakeInMs(), -1);
        c.playing = true;
        c.rate = 2;
        c.since.start();
        feed.sync();
        QVERIFY(feed.wakeInMs() > 350 && feed.wakeInMs() <= 400);
        c.playing = false;
        feed.sync();
        QCOMPARE(feed.wakeInMs(), -1);
        c.valid = false; // the page went away: keep the line, stay asleep
        feed.sync();
        QCOMPARE(feed.index(), 0);
        QCOMPARE(feed.wakeInMs(), -1);
    }

    void followsThePlayback() {
        FakeClock c;
        c.playing = true;
        c.since.start();
        LyricFeed feed([&] { return c.now(); });
        QSignalSpy spy(&feed, &LyricFeed::changed);
        feed.setLyrics(QStringLiteral("x"), threeLines(60));
        QCOMPARE(feed.index(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(feed.index(), 2, 1000);
        QCOMPARE(spy.count(), 3);      // one per line, no extra wake-ups
        QCOMPARE(feed.wakeInMs(), -1); // last line: nothing more to wait for
    }
};

QTEST_GUILESS_MAIN(TestPlainLyrics)
#include "test_plain_lyrics.moc"
