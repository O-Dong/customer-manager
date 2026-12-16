#pragma once

#include <QMainWindow>
#include <QMessageBox>

#include "customerstore.h"

class QAction;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QTableWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onAdd();
    void onUpdate();
    void onDelete();
    void onImport();
    void onExport();
    void onAbout();
    void onSelectionChanged();
    void clearForm();
    void resetFilters();
    void refreshTable();

private:
    void setupActions();
    void setupCentral();
    void setupMenus();
    void setupToolBar();

    void updateActions();
    void updateStats(int shownCount);
    void styleRow(int row, Customer::Grade grade);

    CustomerFilter currentFilter() const;
    Customer readForm() const;
    void fillForm(const Customer &customer);
    bool persist();
    void showMessage(QMessageBox::Icon icon, const QString &title, const QString &text);

    CustomerStore m_store;
    int m_selectedId = -1;

    // 검색 / 필터
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_gradeFilter = nullptr;
    QCheckBox *m_dateFilterCheck = nullptr;
    QDateEdit *m_fromDate = nullptr;
    QDateEdit *m_toDate = nullptr;

    // 목록
    QTableWidget *m_table = nullptr;

    // 입력 폼
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_phoneEdit = nullptr;
    QLineEdit *m_emailEdit = nullptr;
    QLineEdit *m_memoEdit = nullptr;
    QComboBox *m_gradeCombo = nullptr;
    QDateEdit *m_joinDateEdit = nullptr;
    QDateEdit *m_lastVisitEdit = nullptr;

    // 메뉴·툴바 공용 액션
    QAction *m_newAct = nullptr;
    QAction *m_addAct = nullptr;
    QAction *m_updateAct = nullptr;
    QAction *m_deleteAct = nullptr;
    QAction *m_importAct = nullptr;
    QAction *m_exportAct = nullptr;
    QAction *m_findAct = nullptr;

    QLabel *m_statsLabel = nullptr;
};
