#include "lyrics/plain_lyrics.h"

#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <map>

namespace hxdl {

namespace {

// 每个字是若干条带 \pos / \move 的事件, 注音与翻译是独立样式; 不靠生成器的 Name, 只按落定位置与时间还原
enum class Role { Main, Ruby };

struct StyleInfo {
    double size = 40;
    int align = 2;
    double marginV = 0;
};

struct Inst {
    Role role = Role::Main;
    QString style;
    QString text;
    double x = 0;
    double y = 0;
    double size = 40;
    double t0 = 0;
    double t1 = 0;
};

struct Cluster {
    QString style;
    double y = 0;
    double size = 40;
    double t0 = 0;
    double t1 = 0;
    std::vector<Inst> glyphs;
    std::map<int, std::vector<Inst>> rubies; // 按 glyphs 下标
    std::vector<Inst> rubyAll;
};

constexpr double kJoinGap = 0.3;     // 同一字实例的事件之间允许的空档 (秒)
constexpr double kLineOverlap = 0.1; // 归入同一行要求的时间重叠 (秒)
constexpr double kMinLine = 0.3;     // 短于此的行是特效残片

const QRegularExpression &re(const char *pattern,
                             QRegularExpression::PatternOptions o = QRegularExpression::NoPatternOption) {
    // 调用处都传字面量; 解析在后台线程, 每个线程一份
    thread_local QHash<const char *, QRegularExpression> cache;
    auto it = cache.find(pattern);
    if (it == cache.end())
        it = cache.insert(pattern, QRegularExpression(QString::fromUtf8(pattern), o));
    return *it;
}

bool isRubyStyle(const QString &s) {
    return re("(^RB$|^FURI$|furigana|^ruby)", QRegularExpression::CaseInsensitiveOption).match(s).hasMatch();
}

bool isSkipStyle(const QString &s) {
    return re("^(FX|Ptcl|Beat|DECO|TLAT|Staff|Comment|Screen|BackGround)$|TITLE|CARD|^PRO",
              QRegularExpression::CaseInsensitiveOption)
        .match(s)
        .hasMatch();
}

bool hasKana(const QString &s) {
    return re("[\\x{3040}-\\x{30ff}\\x{31f0}-\\x{31ff}]").match(s).hasMatch();
}

bool hasHan(const QString &s) {
    return re("[\\x{3400}-\\x{9fff}\\x{f900}-\\x{faff}]").match(s).hasMatch();
}

// 只由装饰符号组成的文字事件 (粒子, 星星)
bool decorOnly(const QString &s) {
    static const QString marks = QStringLiteral("✦✧★☆✩✪✫✬✭✮✯✰⋆･・·°○●◇◆□■♡♥❤❀✿❁*+.。、~〜-");
    for (const char32_t c : s.toUcs4())
        if (!QChar::isSpace(c) && !marks.contains(QString::fromUcs4(&c, 1)))
            return false;
    return !s.isEmpty();
}

double parseTime(const QString &s) {
    const auto m = re("^(\\d+):(\\d{1,2}):(\\d{1,2}(?:\\.\\d+)?)$").match(s.trimmed());
    if (!m.hasMatch())
        return NAN;
    return m.captured(1).toDouble() * 3600 + m.captured(2).toDouble() * 60 + m.captured(3).toDouble();
}

// 字符宽度估算 (字号的倍数): 全角 1, 半角 0.55
double textWidth(const QString &text, double size) {
    double w = 0;
    for (const char32_t c : text.toUcs4())
        w += c <= 0x24f ? 0.55 : 1;
    return w * size;
}

std::pair<double, double> defaultPos(int align, double marginV, double resX, double resY) {
    const int row = (align - 1) / 3;
    const double y = row == 0 ? resY - marginV : row == 1 ? resY / 2 : marginV;
    return {resX / 2, y};
}

double num(const QString &s, double fallback) {
    bool ok = false;
    const double v = s.toDouble(&ok);
    return ok && v != 0 ? v : fallback;
}

std::vector<Inst> collectInstances(const QString &ass) {
    QHash<QString, StyleInfo> styles;
    double resX = 1920;
    double resY = 1080;
    QString section;
    QStringList styleFmt;
    QStringList eventFmt;
    std::vector<Inst> raw;

    for (const QStringView rawLine : QStringView(ass).split(u'\n')) {
        QString line = rawLine.toString();
        if (line.endsWith(u'\r'))
            line.chop(1);
        qsizetype lead = 0;
        while (lead < line.size() && line.at(lead).isSpace())
            ++lead;
        line.remove(0, lead);
        if (line.startsWith(u'[')) {
            section = line.toLower();
            continue;
        }
        if (section == QLatin1String("[script info]")) {
            const auto m = re("^PlayRes([XY]):\\s*(\\d+)", QRegularExpression::CaseInsensitiveOption).match(line);
            if (m.hasMatch())
                (m.captured(1).toUpper() == QLatin1String("X") ? resX : resY) = m.captured(2).toDouble();
            continue;
        }
        if (line.startsWith(QLatin1String("Format:"))) {
            QStringList f;
            for (const QString &s : line.mid(7).split(u','))
                f << s.trimmed().toLower();
            if (section.contains(QLatin1String("styles")))
                styleFmt = f;
            else if (section == QLatin1String("[events]"))
                eventFmt = f;
            continue;
        }
        if (line.startsWith(QLatin1String("Style:"))) {
            const QStringList p = line.mid(6).split(u',');
            const auto at = [&](const char *k) {
                const qsizetype i = styleFmt.indexOf(QLatin1String(k));
                return i >= 0 && i < p.size() ? p.at(i).trimmed() : QString();
            };
            styles.insert(at("name"), {num(at("fontsize"), 40), int(num(at("alignment"), 2)), num(at("marginv"), 0)});
            continue;
        }
        if (!line.startsWith(QLatin1String("Dialogue:")) || eventFmt.isEmpty())
            continue;

        const QStringList parts = line.mid(9).split(u',');
        const qsizetype n = eventFmt.size();
        if (parts.size() < n)
            continue;
        const auto field = [&](const char *k) {
            const qsizetype i = eventFmt.indexOf(QLatin1String(k));
            return i >= 0 ? parts.at(i).trimmed() : QString();
        };
        const QString text = parts.mid(n - 1).join(u',');
        const QString style = field("style");
        if (isSkipStyle(style) || field("name").startsWith(QLatin1String("fx:")))
            continue;

        QString tags;
        for (auto it = re("\\{[^}]*\\}").globalMatch(text); it.hasNext();)
            tags += it.next().captured(0);
        if (tags.contains(re("\\\\p[1-9]")) && !tags.contains(QLatin1String("\\p0")))
            continue;
        QString plain = text;
        plain.remove(re("\\{[^}]*\\}"))
            .replace(re("\\\\[Nn]"), QStringLiteral(" "))
            .replace(QLatin1String("\\h"), QLatin1String(" "));
        plain = plain.trimmed();
        if (plain.isEmpty() || decorOnly(plain))
            continue;

        const double t0 = parseTime(field("start"));
        const double t1 = parseTime(field("end"));
        if (!(t1 > t0))
            continue;

        const StyleInfo st = styles.value(style, StyleInfo{});
        const auto fs = re("\\\\fs(\\d+(?:\\.\\d+)?)").match(tags);
        const double size = fs.hasMatch() ? fs.captured(1).toDouble() : st.size;
        double x = 0;
        double y = 0;
        const auto pos = re("\\\\pos\\(\\s*([-\\d.]+)\\s*,\\s*([-\\d.]+)").match(tags);
        const auto mv =
            re("\\\\move\\(\\s*[-\\d.]+\\s*,\\s*[-\\d.]+\\s*,\\s*([-\\d.]+)\\s*,\\s*([-\\d.]+)").match(tags);
        if (pos.hasMatch()) {
            x = pos.captured(1).toDouble();
            y = pos.captured(2).toDouble();
        } else if (mv.hasMatch()) {
            x = mv.captured(1).toDouble();
            y = mv.captured(2).toDouble();
        } else {
            const auto an = re("\\\\an(\\d)").match(tags);
            std::tie(x, y) = defaultPos(an.hasMatch() ? an.captured(1).toInt() : st.align,
                                        num(field("marginv"), st.marginV), resX, resY);
        }
        raw.push_back({isRubyStyle(style) ? Role::Ruby : Role::Main, style, plain, x, y, size, t0, t1});
    }

    // 合并: 同角色同文字, 位置在字号的 0.3 倍内, 时间相接
    std::stable_sort(raw.begin(), raw.end(), [](const Inst &a, const Inst &b) { return a.t0 < b.t0; });
    QHash<QString, std::vector<size_t>> open;
    std::vector<Inst> out;
    for (const Inst &e : raw) {
        const QString key = QString::number(int(e.role)) + QChar(0) + e.text;
        std::vector<size_t> &list = open[key];
        Inst *hit = nullptr;
        for (qsizetype i = qsizetype(list.size()) - 1; i >= 0; --i) {
            Inst &c = out[list[size_t(i)]];
            if (c.t1 + kJoinGap < e.t0) {
                list.erase(list.begin() + i);
                continue;
            }
            const double tol = std::max(c.size, e.size) * 0.3;
            if (std::abs(c.x - e.x) <= tol && std::abs(c.y - e.y) <= tol) {
                hit = &c;
                break;
            }
        }
        if (hit) {
            hit->t1 = std::max(hit->t1, e.t1);
            continue;
        }
        list.push_back(out.size());
        out.push_back(e);
    }
    std::stable_sort(out.begin(), out.end(), [](const Inst &a, const Inst &b) { return a.t0 < b.t0; });
    return out;
}

// 与另一行同时出现, 字几乎都能在那行原位找到的行, 是那行的残影层
std::vector<Cluster> dropShadowLines(std::vector<Cluster> lines) {
    std::vector<size_t> bySize(lines.size());
    for (size_t i = 0; i < bySize.size(); ++i)
        bySize[i] = i;
    std::stable_sort(bySize.begin(), bySize.end(),
                     [&](size_t a, size_t b) { return lines[a].glyphs.size() > lines[b].glyphs.size(); });
    std::vector<bool> dropped(lines.size(), false);
    for (size_t i = 0; i < bySize.size(); ++i) {
        const Cluster &big = lines[bySize[i]];
        if (dropped[bySize[i]])
            continue;
        for (size_t j = i + 1; j < bySize.size(); ++j) {
            const Cluster &small = lines[bySize[j]];
            if (dropped[bySize[j]] || small.style != big.style)
                continue;
            const double overlap = std::min(big.t1, small.t1) - std::max(big.t0, small.t0);
            if (overlap < (small.t1 - small.t0) * 0.5 || std::abs(big.y - small.y) > big.size)
                continue;
            const double tol = big.size * 0.6;
            size_t covered = 0;
            for (const Inst &s : small.glyphs)
                covered += std::any_of(big.glyphs.begin(), big.glyphs.end(),
                                       [&](const Inst &b) { return b.text == s.text && std::abs(b.x - s.x) < tol; });
            if (double(covered) >= double(small.glyphs.size()) * 0.7)
                dropped[bySize[j]] = true;
        }
    }
    std::vector<Cluster> kept;
    for (size_t i = 0; i < lines.size(); ++i)
        if (!dropped[i])
            kept.push_back(std::move(lines[i]));
    return kept;
}

std::vector<Cluster> clusterLines(const std::vector<Inst> &insts) {
    std::vector<Cluster> all;
    std::vector<size_t> active;
    for (const Inst &g : insts) {
        if (g.role != Role::Main)
            continue;
        std::erase_if(active, [&](size_t c) { return all[c].t1 <= g.t0; });
        Cluster *target = nullptr;
        // 从最新的行找起: 换行时旧行还在淡出, 新行的字应进新行
        for (qsizetype i = qsizetype(active.size()) - 1; i >= 0; --i) {
            Cluster &c = all[active[size_t(i)]];
            if (c.style != g.style)
                continue;
            if (std::abs(c.y - g.y) > std::max(c.size, g.size) * 0.55)
                continue;
            if (std::min(c.t1, g.t1) - g.t0 < kLineOverlap)
                continue;
            const double tol = std::max(c.size, g.size) * 0.45;
            if (std::any_of(c.glyphs.begin(), c.glyphs.end(),
                            [&](const Inst &s) { return std::abs(s.x - g.x) < tol && s.text != g.text; }))
                continue;
            target = &c;
            break;
        }
        if (!target) {
            active.push_back(all.size());
            all.push_back({g.style, g.y, g.size, g.t0, g.t1, {}, {}, {}});
            target = &all.back();
        }
        target->t1 = std::max(target->t1, g.t1);
        // 抖动, 残影, 分层描边是同一个字的多份拷贝, 只留一份
        const double tol = g.size * 0.45;
        const auto same = std::find_if(target->glyphs.begin(), target->glyphs.end(),
                                       [&](const Inst &s) { return s.text == g.text && std::abs(s.x - g.x) < tol; });
        if (same != target->glyphs.end())
            same->t1 = std::max(same->t1, g.t1);
        else
            target->glyphs.push_back(g);
    }
    for (Cluster &c : all)
        std::stable_sort(c.glyphs.begin(), c.glyphs.end(), [](const Inst &a, const Inst &b) { return a.x < b.x; });
    return dropShadowLines(std::move(all));
}

// 注音挂到正下方那行横坐标最近的汉字上
void attachRuby(const std::vector<Inst> &insts, std::vector<Cluster> &lines) {
    for (const Inst &r : insts) {
        if (r.role != Role::Ruby)
            continue;
        Cluster *best = nullptr;
        double bestOverlap = 0;
        for (Cluster &c : lines) {
            if (std::none_of(c.glyphs.begin(), c.glyphs.end(), [](const Inst &s) { return hasHan(s.text); }))
                continue;
            const double overlap = std::min(c.t1, r.t1) - std::max(c.t0, r.t0);
            if (overlap <= 0 || r.size >= c.size * 0.8)
                continue;
            const double dy = c.y - r.y;
            if (dy <= 0 || dy > c.size * 1.6)
                continue;
            if (overlap > bestOverlap) {
                best = &c;
                bestOverlap = overlap;
            }
        }
        if (!best)
            continue;
        if (std::any_of(best->rubyAll.begin(), best->rubyAll.end(),
                        [&](const Inst &o) { return o.text == r.text && std::abs(o.x - r.x) < r.size * 0.55; }))
            continue;
        best->rubyAll.push_back(r);
        std::vector<int> pool;
        for (int i = 0; i < int(best->glyphs.size()); ++i)
            if (hasHan(best->glyphs[size_t(i)].text))
                pool.push_back(i);
        if (pool.empty())
            for (int i = 0; i < int(best->glyphs.size()); ++i)
                pool.push_back(i);
        if (pool.empty())
            continue;
        int slot = pool.front();
        for (int i : pool)
            if (std::abs(best->glyphs[size_t(i)].x - r.x) < std::abs(best->glyphs[size_t(slot)].x - r.x))
                slot = i;
        best->rubies[slot].push_back(r);
    }
}

// 一行的文字: 字按横坐标排, 明显的空档处断开
QString lineText(const Cluster &c) {
    QString text;
    const Inst *prev = nullptr;
    for (const Inst &s : c.glyphs) {
        if (prev) {
            const double gap = s.x - prev->x - (textWidth(s.text, s.size) + textWidth(prev->text, prev->size)) / 2;
            const auto latinEnd = re("[A-Za-z0-9]$");
            const auto latinStart = re("^[A-Za-z0-9]");
            const bool cjk = !latinEnd.match(prev->text).hasMatch() || !latinStart.match(s.text).hasMatch();
            if (gap > c.size * (cjk ? 0.9 : 0.25))
                text += u' ';
        }
        text += s.text;
        prev = &s;
    }
    return text.trimmed();
}

} // namespace

PlainLyrics parsePlainLyrics(const QString &ass) {
    const std::vector<Inst> insts = collectInstances(ass);
    std::vector<Cluster> clusters = clusterLines(insts);
    std::erase_if(clusters, [](const Cluster &c) { return c.t1 - c.t0 < kMinLine; });
    attachRuby(insts, clusters);

    enum class Kind { Jp, Tr, Other };
    struct Built {
        double start;
        double end;
        QString text;
        Kind kind;
        bool hasRuby;
        QString translation;
    };
    std::vector<Built> built;
    for (const Cluster &c : clusters) {
        QString text = lineText(c);
        if (text.isEmpty())
            continue;
        const bool ruby = !c.rubies.empty();
        const Kind kind = hasKana(text) || ruby ? Kind::Jp : hasHan(text) ? Kind::Tr : Kind::Other;
        built.push_back({c.t0, c.t1, std::move(text), kind, ruby, {}});
    }
    std::stable_sort(built.begin(), built.end(), [](const Built &a, const Built &b) { return a.start < b.start; });

    // 退场后又以新位置重入的同一句: 文字相同且紧接着出现的合成一句
    std::vector<Built> merged;
    for (Built &l : built) {
        Built *twin = nullptr;
        for (size_t i = merged.size() > 6 ? merged.size() - 6 : 0; i < merged.size() && !twin; ++i)
            if (merged[i].kind == l.kind && merged[i].text == l.text && l.start <= merged[i].end + 1)
                twin = &merged[i];
        if (twin) {
            twin->end = std::max(twin->end, l.end);
            twin->hasRuby = twin->hasRuby || l.hasRuby;
            continue;
        }
        merged.push_back(std::move(l));
    }

    // 翻译挂到时间重叠最多的日文行上
    const bool anyJp = std::any_of(merged.begin(), merged.end(), [](const Built &b) { return b.kind == Kind::Jp; });
    std::vector<size_t> standalone;
    for (size_t i = 0; i < merged.size(); ++i) {
        const Built &l = merged[i];
        if (l.kind != Kind::Tr || !anyJp) {
            standalone.push_back(i);
            continue;
        }
        Built *best = nullptr;
        double bestOverlap = 0;
        for (Built &j : merged) {
            if (j.kind != Kind::Jp)
                continue;
            const double overlap = std::min(j.end, l.end) - std::max(j.start, l.start);
            if (overlap > bestOverlap) {
                best = &j;
                bestOverlap = overlap;
            }
        }
        if (best && bestOverlap >= (l.end - l.start) * 0.3)
            best->translation = best->translation.isEmpty() ? l.text : best->translation + u' ' + l.text;
        else
            standalone.push_back(i);
    }

    PlainLyrics out;
    for (size_t i : standalone) {
        const Built &b = merged[i];
        out.lines.push_back(
            {qint64(std::llround(b.start * 1000)), qint64(std::llround(b.end * 1000)), b.text, b.translation});
    }
    std::stable_sort(out.lines.begin(), out.lines.end(),
                     [](const PlainLine &a, const PlainLine &b) { return a.startMs < b.startMs; });
    for (const Cluster &c : clusters)
        for (const auto &[slot, list] : c.rubies)
            out.rubyCount += list.empty() ? 0 : 1;
    return out;
}

int currentLineIndex(const std::vector<PlainLine> &lines, qint64 ms) {
    const auto it =
        std::upper_bound(lines.begin(), lines.end(), ms, [](qint64 t, const PlainLine &l) { return t < l.startMs; });
    return int(it - lines.begin()) - 1;
}

} // namespace hxdl
