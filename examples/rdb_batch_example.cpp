#include <IOTechi/Database/RdbBatchOperator.h>

#include <QCoreApplication>
#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVector>

using namespace IOTechi::Database;

struct UserRecord
{
    int id = 0;
    QString name;
    QString email;
    bool enabled = true;
};

namespace
{
TableMapping<UserRecord> createUserMapping()
{
    return TableMapping<UserRecord>
    {
        QStringLiteral("users"),
        {
            mapColumn(QStringLiteral("id"), &UserRecord::id, generatedKeyColumn()),
            mapColumn(QStringLiteral("name"), &UserRecord::name),
            mapColumn(QStringLiteral("email"), &UserRecord::email),
            mapColumn(QStringLiteral("enabled"), &UserRecord::enabled),
        }
    };
}

bool execSql(QSqlDatabase& database, const QString& sql)
{
    QSqlQuery query(database);
    if (!query.exec(sql))
    {
        qWarning() << query.lastError().text();
        return false;
    }

    return true;
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    database.setDatabaseName(QStringLiteral(":memory:"));
    if (!database.open())
    {
        qWarning() << database.lastError().text();
        return 1;
    }

    if (!execSql(database,
            QStringLiteral("CREATE TABLE users ("
                           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                           "name TEXT NOT NULL,"
                           "email TEXT NOT NULL,"
                           "enabled INTEGER NOT NULL)")))
    {
        return 1;
    }

    RdbBatchOperator<UserRecord> users(database, createUserMapping());

    const QVector<UserRecord> newUsers
    {
        { 0, QStringLiteral("Kim"), QStringLiteral("kim@example.com"), true },
        { 0, QStringLiteral("Lee"), QStringLiteral("lee@example.com"), true },
    };

    const OperationResult insertResult = users.insertBatch(newUsers);
    if (!insertResult)
    {
        qWarning() << insertResult.message << insertResult.error.text();
        return 1;
    }

    SelectOptions selectOptions;
    selectOptions.filters.append({ QStringLiteral("enabled"), Comparison::Equal, true });
    selectOptions.orderBy.append({ QStringLiteral("id"), SortDirection::Ascending });

    auto selected = users.select(selectOptions);
    if (!selected)
    {
        qWarning() << selected.message << selected.error.text();
        return 1;
    }

    if (!selected.rows.isEmpty())
    {
        UserRecord first = selected.rows.first();
        first.email = QStringLiteral("updated@example.com");

        const OperationResult updateResult = users.update(first);
        if (!updateResult)
        {
            qWarning() << updateResult.message << updateResult.error.text();
            return 1;
        }

        const OperationResult deleteResult = users.remove(first);
        if (!deleteResult)
        {
            qWarning() << deleteResult.message << deleteResult.error.text();
            return 1;
        }
    }

    qDebug() << "Qt RDB batch example completed.";
    return 0;
}
