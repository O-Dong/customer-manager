#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

#include "customer.h"

// 목록 조회 조건
struct CustomerFilter
{
    QString keyword;                       // 이름/전화/이메일/메모 부분 일치
    std::optional<Customer::Grade> grade;  // 비어 있으면 전체 등급
    QDate joinFrom;                        // invalid면 조건 없음
    QDate joinTo;
};

// CSV 가져오기 결과
struct ImportResult
{
    int added = 0;
    int skipped = 0;
    QStringList messages; // 건너뛴 행과 이유
};

// 고객 데이터 관리 + JSON 저장 + CSV 입출력 (UI와 분리 → 단위 테스트 가능)
class CustomerStore
{
public:
    explicit CustomerStore(const QString &filePath);

    // JSON 저장/불러오기 (데스크톱: 파일, 웹: 브라우저 localStorage)
    bool load();
    bool save();
    QString errorString() const { return m_error; }

    // 조회
    const QList<Customer> &all() const { return m_customers; }
    const Customer *find(int id) const;
    QList<Customer> filter(const CustomerFilter &filter) const;
    int countByGrade(Customer::Grade grade) const;

    // 변경
    int add(const Customer &customer); // 새 id를 부여해 반환
    bool update(const Customer &customer);
    bool remove(int id);

    // 같은 전화번호가 이미 있는지 (하이픈 무시, excludeId는 수정 중인 본인 제외용)
    bool hasPhone(const QString &phone, int excludeId = -1) const;

    // 입력값 검사: 문제가 없으면 빈 문자열, 있으면 오류 메시지
    static QString validate(const Customer &customer);

    // CSV (엑셀에서 바로 열 수 있도록 UTF-8 BOM 포함)
    QByteArray exportCsvData(const QList<Customer> &customers) const;
    ImportResult importCsvData(const QByteArray &data);
    bool exportCsv(const QString &path, const QList<Customer> &customers);
    bool importCsv(const QString &path, ImportResult *result);

private:
    bool loadFromJson(const QByteArray &json);
    QByteArray toJson() const;

    QString m_filePath;
    QList<Customer> m_customers;
    int m_nextId = 1;
    QString m_error;
};
