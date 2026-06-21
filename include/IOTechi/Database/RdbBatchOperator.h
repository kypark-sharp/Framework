#pragma once

#include <QSqlDatabase>
#include <QSqlDriver>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <QVariant>
#include <QVector>

#include <functional>
#include <type_traits>
#include <utility>

namespace IOTechi::Database
{
/// <summary>
/// 컬럼이 CRUD 동작에 참여하는 방식을 정의한다.
/// </summary>
struct ColumnOptions
{
    bool key = false;
    bool insertable = true;
    bool updatable = true;
    bool selectable = true;
};

/// <summary>
/// 수정 대상에서 제외되는 기본 키 컬럼 옵션을 생성한다.
/// </summary>
inline ColumnOptions keyColumn(bool insertable = true)
{
    ColumnOptions options;
    options.key = true;
    options.insertable = insertable;
    options.updatable = false;
    options.selectable = true;
    return options;
}

/// <summary>
/// 데이터베이스가 생성하는 기본 키 컬럼 옵션을 생성한다.
/// </summary>
inline ColumnOptions generatedKeyColumn()
{
    return keyColumn(false);
}

/// <summary>
/// 엔티티의 한 멤버와 RDB 컬럼 사이의 매핑을 나타낸다.
/// </summary>
template <typename TEntity>
struct ColumnMapping
{
    QString name;
    std::function<QVariant(const TEntity&)> read;
    std::function<void(TEntity&, const QVariant&)> write;
    ColumnOptions options;
};

/// <summary>
/// 엔티티 멤버 포인터를 사용해 컬럼 매핑을 생성한다.
/// </summary>
template <typename TEntity, typename TValue>
ColumnMapping<TEntity> mapColumn(
    const QString& name,
    TValue TEntity::*member,
    ColumnOptions options = {})
{
    return ColumnMapping<TEntity>
    {
        name,
        [member](const TEntity& entity) -> QVariant
        {
            return QVariant::fromValue(entity.*member);
        },
        [member](TEntity& entity, const QVariant& value)
        {
            entity.*member = value.value<TValue>();
        },
        options
    };
}

/// <summary>
/// 사용자 정의 변환 함수로 컬럼 매핑을 생성한다.
/// </summary>
template <typename TEntity>
ColumnMapping<TEntity> mapColumn(
    const QString& name,
    std::function<QVariant(const TEntity&)> read,
    std::function<void(TEntity&, const QVariant&)> write,
    ColumnOptions options = {})
{
    return ColumnMapping<TEntity> { name, std::move(read), std::move(write), options };
}

/// <summary>
/// 엔티티와 연결할 RDB 테이블 정보를 나타낸다.
/// </summary>
template <typename TEntity>
struct TableMapping
{
    QString tableName;
    QVector<ColumnMapping<TEntity>> columns;
};

/// <summary>
/// WHERE 절에서 사용할 비교 연산을 제한된 enum으로 정의한다.
/// </summary>
enum class Comparison
{
    Equal,
    NotEqual,
    Less,
    LessOrEqual,
    Greater,
    GreaterOrEqual,
    Like,
    In,
    IsNull,
    IsNotNull,
};

/// <summary>
/// SELECT와 DELETE 조건을 나타낸다.
/// </summary>
struct QueryFilter
{
    QString columnName;
    Comparison comparison = Comparison::Equal;
    QVariant value;
};

/// <summary>
/// SELECT 정렬 방향을 나타낸다.
/// </summary>
enum class SortDirection
{
    Ascending,
    Descending,
};

/// <summary>
/// SELECT ORDER BY 절의 컬럼과 방향을 나타낸다.
/// </summary>
struct OrderBy
{
    QString columnName;
    SortDirection direction = SortDirection::Ascending;
};

/// <summary>
/// 배치 실행 시 트랜잭션과 청크 크기를 제어한다.
/// </summary>
struct BatchOptions
{
    bool useTransaction = true;
    int chunkSize = 1000;
};

/// <summary>
/// SELECT 요청의 필터, 정렬, 페이징 옵션을 나타낸다.
/// </summary>
struct SelectOptions
{
    QVector<QueryFilter> filters;
    QVector<OrderBy> orderBy;
    int limit = -1;
    int offset = -1;
};

/// <summary>
/// INSERT, UPDATE, DELETE 실행 결과를 나타낸다.
/// </summary>
struct OperationResult
{
    bool ok = false;
    int affectedRows = 0;
    QString message;
    QSqlError error;

    explicit operator bool() const
    {
        return ok;
    }

    static OperationResult success(int affectedRows)
    {
        return OperationResult { true, affectedRows, {}, {} };
    }

    static OperationResult failure(const QString& message, const QSqlError& error = {})
    {
        return OperationResult { false, 0, message, error };
    }
};

/// <summary>
/// SELECT 실행 결과와 조회된 엔티티 목록을 나타낸다.
/// </summary>
template <typename TEntity>
struct SelectResult
{
    bool ok = false;
    QVector<TEntity> rows;
    QString message;
    QSqlError error;

    explicit operator bool() const
    {
        return ok;
    }

    static SelectResult success(QVector<TEntity> rows)
    {
        return SelectResult { true, std::move(rows), {}, {} };
    }

    static SelectResult failure(const QString& message, const QSqlError& error = {})
    {
        return SelectResult { false, {}, message, error };
    }
};

namespace detail
{
inline QString comparisonSql(Comparison comparison)
{
    switch (comparison)
    {
    case Comparison::Equal:
        return QStringLiteral("=");
    case Comparison::NotEqual:
        return QStringLiteral("<>");
    case Comparison::Less:
        return QStringLiteral("<");
    case Comparison::LessOrEqual:
        return QStringLiteral("<=");
    case Comparison::Greater:
        return QStringLiteral(">");
    case Comparison::GreaterOrEqual:
        return QStringLiteral(">=");
    case Comparison::Like:
        return QStringLiteral("LIKE");
    case Comparison::In:
        return QStringLiteral("IN");
    case Comparison::IsNull:
        return QStringLiteral("IS NULL");
    case Comparison::IsNotNull:
        return QStringLiteral("IS NOT NULL");
    }

    return {};
}
} // namespace detail

/// <summary>
/// Qt SQL을 사용해 엔티티 단위의 범용 RDB 배치 CRUD 작업을 수행한다.
/// </summary>
template <typename TEntity>
class RdbBatchOperator
{
public:
    RdbBatchOperator(QSqlDatabase database, TableMapping<TEntity> mapping)
        : m_database(std::move(database))
        , m_mapping(std::move(mapping))
    {
    }

    OperationResult insert(const TEntity& entity, const BatchOptions& options = {}) const
    {
        QVector<TEntity> entities;
        entities.append(entity);
        return insertBatch(entities, options);
    }

    OperationResult insertBatch(const QVector<TEntity>& entities, const BatchOptions& options = {}) const
    {
        if (entities.isEmpty())
        {
            return OperationResult::success(0);
        }

        const auto validation = validateMapping();
        if (!validation.ok)
        {
            return validation;
        }

        const auto columns = filteredColumns([](const ColumnMapping<TEntity>& column)
        {
            return column.options.insertable && static_cast<bool>(column.read);
        });

        if (columns.isEmpty())
        {
            return OperationResult::failure(QStringLiteral("Insertable column is not configured."));
        }

        const QString sql = QStringLiteral("INSERT INTO %1 (%2) VALUES (%3)")
            .arg(escapeTableName(m_mapping.tableName),
                joinColumnNames(columns),
                placeholders(columns.size()));

        return executeBatch(sql, columns, {}, entities, options);
    }

    OperationResult update(const TEntity& entity, const BatchOptions& options = {}) const
    {
        QVector<TEntity> entities;
        entities.append(entity);
        return updateBatch(entities, options);
    }

    OperationResult updateBatch(const QVector<TEntity>& entities, const BatchOptions& options = {}) const
    {
        if (entities.isEmpty())
        {
            return OperationResult::success(0);
        }

        const auto validation = validateMapping();
        if (!validation.ok)
        {
            return validation;
        }

        const auto setColumns = filteredColumns([](const ColumnMapping<TEntity>& column)
        {
            return !column.options.key
                && column.options.updatable
                && static_cast<bool>(column.read);
        });
        const auto keyColumns = filteredColumns([](const ColumnMapping<TEntity>& column)
        {
            return column.options.key && static_cast<bool>(column.read);
        });

        if (setColumns.isEmpty())
        {
            return OperationResult::failure(QStringLiteral("Updatable column is not configured."));
        }

        if (keyColumns.isEmpty())
        {
            return OperationResult::failure(QStringLiteral("Key column is required for update."));
        }

        QStringList setStatements;
        setStatements.reserve(setColumns.size());
        for (const auto& column : setColumns)
        {
            setStatements.append(QStringLiteral("%1 = ?").arg(escapeFieldName(column.name)));
        }

        const QString sql = QStringLiteral("UPDATE %1 SET %2 WHERE %3")
            .arg(escapeTableName(m_mapping.tableName),
                setStatements.join(QStringLiteral(", ")),
                keyPredicate(keyColumns));

        return executeBatch(sql, setColumns, keyColumns, entities, options);
    }

    SelectResult<TEntity> select(const SelectOptions& options = {}) const
    {
        static_assert(std::is_default_constructible<TEntity>::value,
            "TEntity must be default constructible because SELECT creates result instances.");

        const auto validation = validateMapping();
        if (!validation.ok)
        {
            return SelectResult<TEntity>::failure(validation.message, validation.error);
        }

        const auto selectColumns = filteredColumns([](const ColumnMapping<TEntity>& column)
        {
            return column.options.selectable;
        });

        if (selectColumns.isEmpty())
        {
            return SelectResult<TEntity>::failure(QStringLiteral("Selectable column is not configured."));
        }

        QString sql = QStringLiteral("SELECT %1 FROM %2")
            .arg(joinColumnNames(selectColumns), escapeTableName(m_mapping.tableName));

        const auto whereClause = buildWhereClause(options.filters);
        if (!whereClause.message.isEmpty())
        {
            return SelectResult<TEntity>::failure(whereClause.message);
        }

        if (!whereClause.sql.isEmpty())
        {
            sql += QStringLiteral(" WHERE ") + whereClause.sql;
        }

        if (!options.orderBy.isEmpty())
        {
            const auto orderSql = buildOrderBy(options.orderBy);
            if (orderSql.startsWith(QStringLiteral("ERROR:")))
            {
                return SelectResult<TEntity>::failure(orderSql.mid(6));
            }

            sql += QStringLiteral(" ORDER BY ") + orderSql;
        }

        if (options.limit >= 0)
        {
            sql += QStringLiteral(" LIMIT ?");
        }

        if (options.offset >= 0)
        {
            sql += QStringLiteral(" OFFSET ?");
        }

        QSqlQuery query(m_database);
        if (!query.prepare(sql))
        {
            return SelectResult<TEntity>::failure(query.lastError().text(), query.lastError());
        }

        bindValues(query, whereClause.values);
        if (options.limit >= 0)
        {
            query.addBindValue(options.limit);
        }

        if (options.offset >= 0)
        {
            query.addBindValue(options.offset);
        }

        if (!query.exec())
        {
            return SelectResult<TEntity>::failure(query.lastError().text(), query.lastError());
        }

        QVector<TEntity> rows;
        while (query.next())
        {
            TEntity entity {};
            for (int index = 0; index < selectColumns.size(); ++index)
            {
                const auto& column = selectColumns[index];
                if (column.write)
                {
                    column.write(entity, query.value(index));
                }
            }

            rows.append(std::move(entity));
        }

        return SelectResult<TEntity>::success(std::move(rows));
    }

    OperationResult remove(const TEntity& entity, const BatchOptions& options = {}) const
    {
        QVector<TEntity> entities;
        entities.append(entity);
        return removeBatch(entities, options);
    }

    OperationResult removeBatch(const QVector<TEntity>& entities, const BatchOptions& options = {}) const
    {
        if (entities.isEmpty())
        {
            return OperationResult::success(0);
        }

        const auto validation = validateMapping();
        if (!validation.ok)
        {
            return validation;
        }

        const auto keyColumns = filteredColumns([](const ColumnMapping<TEntity>& column)
        {
            return column.options.key && static_cast<bool>(column.read);
        });

        if (keyColumns.isEmpty())
        {
            return OperationResult::failure(QStringLiteral("Key column is required for delete."));
        }

        const QString sql = QStringLiteral("DELETE FROM %1 WHERE %2")
            .arg(escapeTableName(m_mapping.tableName), keyPredicate(keyColumns));

        return executeBatch(sql, {}, keyColumns, entities, options);
    }

    OperationResult removeWhere(const QVector<QueryFilter>& filters, const BatchOptions& options = {}) const
    {
        if (filters.isEmpty())
        {
            return OperationResult::failure(
                QStringLiteral("Delete filter is empty. Use removeAll() when deleting every row is intended."));
        }

        return removeWhereInternal(filters, options);
    }

    OperationResult removeAll(const BatchOptions& options = {}) const
    {
        return removeWhereInternal({}, options);
    }

private:
    struct WhereBuildResult
    {
        QString sql;
        QVector<QVariant> values;
        QString message;
    };

    using ColumnPredicate = std::function<bool(const ColumnMapping<TEntity>&)>;

    OperationResult validateMapping() const
    {
        if (!m_database.isValid())
        {
            return OperationResult::failure(QStringLiteral("Database handle is invalid."));
        }

        if (!m_database.isOpen())
        {
            return OperationResult::failure(QStringLiteral("Database connection is not open."));
        }

        if (m_mapping.tableName.trimmed().isEmpty())
        {
            return OperationResult::failure(QStringLiteral("Table name is empty."));
        }

        if (m_mapping.columns.isEmpty())
        {
            return OperationResult::failure(QStringLiteral("Column mapping is empty."));
        }

        for (const auto& column : m_mapping.columns)
        {
            if (column.name.trimmed().isEmpty())
            {
                return OperationResult::failure(QStringLiteral("Column name is empty."));
            }
        }

        return OperationResult::success(0);
    }

    OperationResult executeBatch(
        const QString& sql,
        const QVector<ColumnMapping<TEntity>>& valueColumns,
        const QVector<ColumnMapping<TEntity>>& keyColumns,
        const QVector<TEntity>& entities,
        const BatchOptions& options) const
    {
        int affectedRows = 0;
        const int chunkSize = options.chunkSize > 0 ? options.chunkSize : entities.size();

        if (options.useTransaction && !m_database.transaction())
        {
            return OperationResult::failure(m_database.lastError().text(), m_database.lastError());
        }

        for (int offset = 0; offset < entities.size(); offset += chunkSize)
        {
            const int count = qMin(chunkSize, entities.size() - offset);
            QSqlQuery query(m_database);
            if (!query.prepare(sql))
            {
                rollbackIfNeeded(options);
                return OperationResult::failure(query.lastError().text(), query.lastError());
            }

            addBatchBindValues(query, valueColumns, entities, offset, count);
            addBatchBindValues(query, keyColumns, entities, offset, count);

            if (!query.execBatch())
            {
                rollbackIfNeeded(options);
                return OperationResult::failure(query.lastError().text(), query.lastError());
            }

            const int rows = query.numRowsAffected();
            affectedRows += rows >= 0 ? rows : count;
        }

        if (options.useTransaction && !m_database.commit())
        {
            return OperationResult::failure(m_database.lastError().text(), m_database.lastError());
        }

        return OperationResult::success(affectedRows);
    }

    OperationResult removeWhereInternal(const QVector<QueryFilter>& filters, const BatchOptions& options) const
    {
        const auto validation = validateMapping();
        if (!validation.ok)
        {
            return validation;
        }

        QString sql = QStringLiteral("DELETE FROM %1").arg(escapeTableName(m_mapping.tableName));
        const auto whereClause = buildWhereClause(filters);
        if (!whereClause.message.isEmpty())
        {
            return OperationResult::failure(whereClause.message);
        }

        if (!whereClause.sql.isEmpty())
        {
            sql += QStringLiteral(" WHERE ") + whereClause.sql;
        }

        if (options.useTransaction && !m_database.transaction())
        {
            return OperationResult::failure(m_database.lastError().text(), m_database.lastError());
        }

        QSqlQuery query(m_database);
        if (!query.prepare(sql))
        {
            rollbackIfNeeded(options);
            return OperationResult::failure(query.lastError().text(), query.lastError());
        }

        bindValues(query, whereClause.values);
        if (!query.exec())
        {
            rollbackIfNeeded(options);
            return OperationResult::failure(query.lastError().text(), query.lastError());
        }

        const int rows = query.numRowsAffected();
        if (options.useTransaction && !m_database.commit())
        {
            return OperationResult::failure(m_database.lastError().text(), m_database.lastError());
        }

        return OperationResult::success(rows >= 0 ? rows : 0);
    }

    void rollbackIfNeeded(const BatchOptions& options) const
    {
        if (options.useTransaction)
        {
            m_database.rollback();
        }
    }

    QVector<ColumnMapping<TEntity>> filteredColumns(const ColumnPredicate& predicate) const
    {
        QVector<ColumnMapping<TEntity>> columns;
        for (const auto& column : m_mapping.columns)
        {
            if (predicate(column))
            {
                columns.append(column);
            }
        }

        return columns;
    }

    QString joinColumnNames(const QVector<ColumnMapping<TEntity>>& columns) const
    {
        QStringList names;
        names.reserve(columns.size());
        for (const auto& column : columns)
        {
            names.append(escapeFieldName(column.name));
        }

        return names.join(QStringLiteral(", "));
    }

    QString keyPredicate(const QVector<ColumnMapping<TEntity>>& keyColumns) const
    {
        QStringList predicates;
        predicates.reserve(keyColumns.size());
        for (const auto& column : keyColumns)
        {
            predicates.append(QStringLiteral("%1 = ?").arg(escapeFieldName(column.name)));
        }

        return predicates.join(QStringLiteral(" AND "));
    }

    QString placeholders(int count) const
    {
        QStringList values;
        values.reserve(count);
        for (int index = 0; index < count; ++index)
        {
            values.append(QStringLiteral("?"));
        }

        return values.join(QStringLiteral(", "));
    }

    void addBatchBindValues(
        QSqlQuery& query,
        const QVector<ColumnMapping<TEntity>>& columns,
        const QVector<TEntity>& entities,
        int offset,
        int count) const
    {
        for (const auto& column : columns)
        {
            QVariantList values;
            values.reserve(count);
            for (int index = 0; index < count; ++index)
            {
                values.append(column.read(entities[offset + index]));
            }

            query.addBindValue(values);
        }
    }

    void bindValues(QSqlQuery& query, const QVector<QVariant>& values) const
    {
        for (const auto& value : values)
        {
            query.addBindValue(value);
        }
    }

    WhereBuildResult buildWhereClause(const QVector<QueryFilter>& filters) const
    {
        QStringList predicates;
        QVector<QVariant> values;

        for (const auto& filter : filters)
        {
            if (!hasColumn(filter.columnName))
            {
                return { {}, {}, QStringLiteral("Filter column is not mapped: %1").arg(filter.columnName) };
            }

            const QString column = escapeFieldName(filter.columnName);
            if (filter.comparison == Comparison::IsNull || filter.comparison == Comparison::IsNotNull)
            {
                predicates.append(QStringLiteral("%1 %2").arg(column, detail::comparisonSql(filter.comparison)));
                continue;
            }

            if (filter.comparison == Comparison::In)
            {
                const QVariantList inValues = filter.value.toList();
                if (inValues.isEmpty())
                {
                    predicates.append(QStringLiteral("1 = 0"));
                    continue;
                }

                predicates.append(QStringLiteral("%1 IN (%2)").arg(column, placeholders(inValues.size())));
                for (const auto& value : inValues)
                {
                    values.append(value);
                }

                continue;
            }

            predicates.append(QStringLiteral("%1 %2 ?").arg(column, detail::comparisonSql(filter.comparison)));
            values.append(filter.value);
        }

        return { predicates.join(QStringLiteral(" AND ")), values, {} };
    }

    QString buildOrderBy(const QVector<OrderBy>& orderBy) const
    {
        QStringList statements;
        statements.reserve(orderBy.size());
        for (const auto& item : orderBy)
        {
            if (!hasColumn(item.columnName))
            {
                return QStringLiteral("ERROR:Order column is not mapped: %1").arg(item.columnName);
            }

            const QString direction = item.direction == SortDirection::Ascending
                ? QStringLiteral("ASC")
                : QStringLiteral("DESC");
            statements.append(QStringLiteral("%1 %2").arg(escapeFieldName(item.columnName), direction));
        }

        return statements.join(QStringLiteral(", "));
    }

    bool hasColumn(const QString& columnName) const
    {
        for (const auto& column : m_mapping.columns)
        {
            if (column.name == columnName)
            {
                return true;
            }
        }

        return false;
    }

    QString escapeTableName(const QString& name) const
    {
        return escapeQualifiedIdentifier(name, QSqlDriver::TableName);
    }

    QString escapeFieldName(const QString& name) const
    {
        return escapeQualifiedIdentifier(name, QSqlDriver::FieldName);
    }

    QString escapeQualifiedIdentifier(const QString& identifier, QSqlDriver::IdentifierType type) const
    {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        const QStringList parts = identifier.split(QLatin1Char('.'), QString::SkipEmptyParts);
#else
        const QStringList parts = identifier.split(QLatin1Char('.'), Qt::SkipEmptyParts);
#endif
        QStringList escapedParts;
        escapedParts.reserve(parts.size());

        for (const auto& part : parts)
        {
            escapedParts.append(escapeIdentifier(part, type));
        }

        return escapedParts.join(QLatin1Char('.'));
    }

    QString escapeIdentifier(const QString& identifier, QSqlDriver::IdentifierType type) const
    {
        if (m_database.driver())
        {
            const QString escaped = m_database.driver()->escapeIdentifier(identifier, type);
            if (!escaped.isEmpty())
            {
                return escaped;
            }
        }

        QString escaped = identifier;
        escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QStringLiteral("\"%1\"").arg(escaped);
    }

    mutable QSqlDatabase m_database;
    TableMapping<TEntity> m_mapping;
};
} // namespace IOTechi::Database
