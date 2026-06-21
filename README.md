# Framework

Qt SQL 기반 RDB 배치 오퍼레이션 유틸리티를 제공합니다.

## RdbBatchOperator

`IOTechi::Database::RdbBatchOperator<TEntity>`는 Qt의 `QSqlDatabase`와
`QSqlQuery::execBatch()`를 사용해 엔티티 단위의 입력, 수정, 검색, 삭제를
범용적으로 수행합니다.

- DB 종류는 `QSqlDatabase` 연결이 결정합니다.
- 테이블과 컬럼은 `TableMapping<TEntity>`로 외부에서 지정합니다.
- 템플릿은 엔티티 타입과 멤버 매핑에만 사용해 호출부를 간결하게 유지합니다.
- 수정/삭제는 `keyColumn()` 또는 `generatedKeyColumn()`으로 지정한 키 컬럼을 기준으로 실행합니다.
- `removeWhere()`는 실수로 전체 삭제가 발생하지 않도록 빈 조건을 거부하며, 전체 삭제는 `removeAll()`을 명시적으로 호출합니다.

```cpp
struct UserRecord
{
    int id = 0;
    QString name;
    QString email;
    bool enabled = true;
};

TableMapping<UserRecord> mapping
{
    QStringLiteral("users"),
    {
        mapColumn(QStringLiteral("id"), &UserRecord::id, generatedKeyColumn()),
        mapColumn(QStringLiteral("name"), &UserRecord::name),
        mapColumn(QStringLiteral("email"), &UserRecord::email),
        mapColumn(QStringLiteral("enabled"), &UserRecord::enabled),
    }
};

RdbBatchOperator<UserRecord> users(database, mapping);

users.insertBatch({
    { 0, QStringLiteral("Kim"), QStringLiteral("kim@example.com"), true },
    { 0, QStringLiteral("Lee"), QStringLiteral("lee@example.com"), true },
});

SelectOptions options;
options.filters.append({ QStringLiteral("enabled"), Comparison::Equal, true });
auto selected = users.select(options);
```

빌드 예제:

```bash
cmake -S . -B build
cmake --build build
```
