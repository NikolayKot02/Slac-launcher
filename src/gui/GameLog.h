#pragma once
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

// Вывод запущенных игр (по имени сборки) — для раздела «Консоль». Только поток интерфейса.
class GameLog : public QObject {
    Q_OBJECT
public:
    static GameLog& instance() {
        static GameLog log;
        return log;
    }

    QStringList lines(const QString& inst) const { return lines_.value(inst); }
    bool isRunning(const QString& inst) const { return running_.contains(inst); }
    // Запускалась ли игра этой сборки с момента открытия лаунчера
    bool hasSession(const QString& inst) const { return lines_.contains(inst); }

    void append(const QString& inst, const QString& line) {
        QStringList& l = lines_[inst];
        l << line;
        if (l.size() > kMaxLines) l.erase(l.begin(), l.begin() + (l.size() - kMaxLines));
        emit lineAdded(inst, line);
    }
    void clear(const QString& inst) {
        lines_[inst].clear();  // ключ остаётся: «в этом сеансе игра запускалась»
        emit cleared(inst);
    }
    void setRunning(const QString& inst, bool on) {
        if (on) running_.insert(inst);
        else running_.remove(inst);
        emit runningChanged(inst, on);
    }
    // Попросить главное окно остановить игру этой сборки
    void requestStop(const QString& inst) { emit stopRequested(inst); }

signals:
    void lineAdded(const QString& inst, const QString& line);
    void cleared(const QString& inst);
    void runningChanged(const QString& inst, bool running);
    void stopRequested(const QString& inst);

private:
    static constexpr int kMaxLines = 20000;
    QHash<QString, QStringList> lines_;
    QSet<QString> running_;
};
