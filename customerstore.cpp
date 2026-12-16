#include "customerstore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>

namespace {

const QStringList kCsvHeader = {"이름", "전화번호", "이메일", "등급", "가입일", "최근방문일", "메모"};

QString normalizePhone(const QString &phone)
{
    QString digits;
    for (const QChar ch : phone) {
        if (ch.isDigit())
            digits.append(ch);
    }
    return digits;
}

QString csvEscape(const QString &field)
{
    if (field.contains(',') || field.contains('"') || field.contains('\n') || field.contains('\r')) {
        QString escaped = field;
        escaped.replace("\"", "\"\"");
        return "\"" + escaped + "\"";
    }
    return field;
}

// 따옴표·쉼표·줄바꿈을 처리하는 간단한 CSV 파서
QList<QStringList> parseCsv(const QString &text)
{
    QList<QStringList> rows;
    QStringList row;
    QString field;
    bool inQuotes = false;

    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < text.size() && text.at(i + 1) == '"') {
                    field.append('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field.append(c);
            }
        } else if (c == '"') {
            inQuotes = true;
        } else if (c == ',') {
            row.append(field);
            field.clear();
        } else if (c == '\n') {
            row.append(field);
            field.clear();
            rows.append(row);
            row.clear();
        } else if (c != '\r') {
            field.append(c);
        }
    }
    if (!field.isEmpty() || !row.isEmpty()) {
        row.append(field);
        rows.append(row);
    }
    return rows;
}

QString dateToText(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

} // namespace

CustomerStore::CustomerStore(const QString &filePath)
    : m_filePath(filePath)
{
}

// ───────────────────────── JSON 저장/불러오기 ─────────────────────────

// 웹(WASM)에선 파일이 새로고침 때 사라지므로 브라우저 localStorage에 저장
#ifdef Q_OS_WASM
namespace {
QSettings webStorage()
{
    return QSettings(QSettings::WebLocalStorageFormat, QSettings::UserScope,
                     "EVISION", "CustomerManager");
}
} // namespace
#endif

bool CustomerStore::load()
{
    m_customers.clear();
    m_nextId = 1;
    m_error.clear();

#ifdef Q_OS_WASM
    const QSettings settings = webStorage();
    if (!settings.contains("customers"))
        return true; // 첫 방문: 빈 목록으로 시작
    return loadFromJson(settings.value("customers").toString().toUtf8());
#else
    QFile file(m_filePath);
    if (!file.exists())
        return true; // 첫 실행: 빈 목록으로 시작

    if (!file.open(QIODevice::ReadOnly)) {
        m_error = QString("파일을 열 수 없습니다: %1").arg(file.errorString());
        return false;
    }
    return loadFromJson(file.readAll());
#endif
}

bool CustomerStore::loadFromJson(const QByteArray &json)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        m_error = QString("데이터 형식이 올바르지 않습니다: %1").arg(parseError.errorString());
        return false;
    }

    for (const QJsonValue &value : doc.array()) {
        Customer c = Customer::fromJson(value.toObject());
        if (c.id < 0)
            continue;
        if (!c.joinDate.isValid()) // 예전 버전 데이터 호환
            c.joinDate = QDate::currentDate();
        m_customers.append(c);
        m_nextId = qMax(m_nextId, c.id + 1);
    }
    return true;
}

QByteArray CustomerStore::toJson() const
{
    QJsonArray array;
    for (const Customer &c : m_customers)
        array.append(c.toJson());
    return QJsonDocument(array).toJson(QJsonDocument::Indented);
}

bool CustomerStore::save()
{
    m_error.clear();

#ifdef Q_OS_WASM
    QSettings settings = webStorage();
    settings.setValue("customers", QString::fromUtf8(toJson()));
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        m_error = "브라우저 저장소에 저장하지 못했습니다.";
        return false;
    }
    return true;
#else
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());

    // QSaveFile: 쓰는 도중 실패해도 기존 파일이 깨지지 않음
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        m_error = QString("파일을 저장할 수 없습니다: %1").arg(file.errorString());
        return false;
    }
    file.write(toJson());
    if (!file.commit()) {
        m_error = QString("파일 저장에 실패했습니다: %1").arg(file.errorString());
        return false;
    }
    return true;
#endif
}

// ───────────────────────── 조회 ─────────────────────────

const Customer *CustomerStore::find(int id) const
{
    for (const Customer &c : m_customers) {
        if (c.id == id)
            return &c;
    }
    return nullptr;
}

QList<Customer> CustomerStore::filter(const CustomerFilter &filter) const
{
    const QString key = filter.keyword.trimmed();

    QList<Customer> result;
    for (const Customer &c : m_customers) {
        if (!key.isEmpty()
            && !c.name.contains(key, Qt::CaseInsensitive)
            && !c.phone.contains(key)
            && !c.email.contains(key, Qt::CaseInsensitive)
            && !c.memo.contains(key, Qt::CaseInsensitive)) {
            continue;
        }
        if (filter.grade && c.grade != *filter.grade)
            continue;
        if (filter.joinFrom.isValid() && (!c.joinDate.isValid() || c.joinDate < filter.joinFrom))
            continue;
        if (filter.joinTo.isValid() && (!c.joinDate.isValid() || c.joinDate > filter.joinTo))
            continue;
        result.append(c);
    }
    return result;
}

int CustomerStore::countByGrade(Customer::Grade grade) const
{
    int count = 0;
    for (const Customer &c : m_customers) {
        if (c.grade == grade)
            ++count;
    }
    return count;
}

// ───────────────────────── 변경 ─────────────────────────

int CustomerStore::add(const Customer &customer)
{
    Customer c = customer;
    c.id = m_nextId++;
    m_customers.append(c);
    return c.id;
}

bool CustomerStore::update(const Customer &customer)
{
    for (Customer &c : m_customers) {
        if (c.id == customer.id) {
            c = customer;
            return true;
        }
    }
    return false;
}

bool CustomerStore::remove(int id)
{
    return m_customers.removeIf([id](const Customer &c) { return c.id == id; }) > 0;
}

bool CustomerStore::hasPhone(const QString &phone, int excludeId) const
{
    const QString target = normalizePhone(phone);
    for (const Customer &c : m_customers) {
        if (c.id != excludeId && normalizePhone(c.phone) == target)
            return true;
    }
    return false;
}

QString CustomerStore::validate(const Customer &c)
{
    static const QRegularExpression phoneRe(R"(^\d{2,3}-?\d{3,4}-?\d{4}$)");
    static const QRegularExpression emailRe(R"(^[^@\s]+@[^@\s]+\.[^@\s]+$)");
    const QDate today = QDate::currentDate();

    if (c.name.trimmed().isEmpty())
        return "이름을 입력해 주세요.";
    if (!phoneRe.match(c.phone).hasMatch())
        return "전화번호 형식이 올바르지 않습니다. (예: 010-1234-5678)";
    if (!c.email.isEmpty() && !emailRe.match(c.email).hasMatch())
        return "이메일 형식이 올바르지 않습니다.";
    if (!c.joinDate.isValid())
        return "가입일을 입력해 주세요.";
    if (c.joinDate > today)
        return "가입일은 오늘 이후일 수 없습니다.";
    if (c.lastVisit.isValid() && c.lastVisit < c.joinDate)
        return "최근 방문일은 가입일보다 빠를 수 없습니다.";
    if (c.lastVisit.isValid() && c.lastVisit > today)
        return "최근 방문일은 오늘 이후일 수 없습니다.";
    return {};
}

// ───────────────────────── CSV ─────────────────────────

QByteArray CustomerStore::exportCsvData(const QList<Customer> &customers) const
{
    QString out;
    out += kCsvHeader.join(',') + "\r\n";
    for (const Customer &c : customers) {
        const QStringList fields = {
            c.name, c.phone, c.email, Customer::gradeLabel(c.grade),
            dateToText(c.joinDate), dateToText(c.lastVisit), c.memo,
        };
        QStringList escaped;
        for (const QString &f : fields)
            escaped.append(csvEscape(f));
        out += escaped.join(',') + "\r\n";
    }
    return QByteArray("\xEF\xBB\xBF") + out.toUtf8(); // UTF-8 BOM: 엑셀에서 한글이 깨지지 않게
}

ImportResult CustomerStore::importCsvData(const QByteArray &data)
{
    ImportResult r;

    QString text = QString::fromUtf8(data);
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);

    const QList<QStringList> rows = parseCsv(text);
    for (int i = 0; i < rows.size(); ++i) {
        const QStringList &row = rows.at(i);
        const int lineNo = i + 1;

        if (i == 0 && row.value(0).trimmed() == kCsvHeader.first())
            continue; // 헤더 행
        if (row.join("").trimmed().isEmpty())
            continue; // 빈 행

        Customer c;
        c.name = row.value(0).trimmed();
        c.phone = row.value(1).trimmed();
        c.email = row.value(2).trimmed();

        const QString gradeText = row.value(3).trimmed();
        bool gradeOk = true;
        c.grade = gradeText.isEmpty() ? Customer::Grade::Normal
                                      : Customer::gradeFromText(gradeText, &gradeOk);

        const QString joinText = row.value(4).trimmed();
        c.joinDate = joinText.isEmpty() ? QDate::currentDate()
                                        : QDate::fromString(joinText, Qt::ISODate);
        c.lastVisit = QDate::fromString(row.value(5).trimmed(), Qt::ISODate);
        c.memo = row.value(6).trimmed();

        QString error;
        if (!gradeOk)
            error = QString("알 수 없는 등급 '%1'").arg(gradeText);
        else if (!joinText.isEmpty() && !c.joinDate.isValid())
            error = "가입일 형식 오류 (예: 2026-01-31)";
        else
            error = validate(c);

        if (error.isEmpty() && hasPhone(c.phone))
            error = "이미 등록된 전화번호";

        if (!error.isEmpty()) {
            ++r.skipped;
            r.messages.append(QString("%1행: %2").arg(lineNo).arg(error));
            continue;
        }

        add(c);
        ++r.added;
    }
    return r;
}

bool CustomerStore::exportCsv(const QString &path, const QList<Customer> &customers)
{
    m_error.clear();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        m_error = QString("파일을 만들 수 없습니다: %1").arg(file.errorString());
        return false;
    }
    file.write(exportCsvData(customers));
    if (!file.commit()) {
        m_error = QString("파일 저장에 실패했습니다: %1").arg(file.errorString());
        return false;
    }
    return true;
}

bool CustomerStore::importCsv(const QString &path, ImportResult *result)
{
    m_error.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = QString("파일을 열 수 없습니다: %1").arg(file.errorString());
        return false;
    }
    const ImportResult r = importCsvData(file.readAll());
    if (result)
        *result = r;
    return true;
}
