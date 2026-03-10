#include "IDataBaseModel.h"
#include <QSqlQuery>
#include <QDebug>
#include <QSqlError>
#include <QSqlRecord>
#include <QSettings>
#include <QMutex>
#include <QMutexLocker>
#include <QCoreApplication>

// 连接池单例
class DatabaseConnectionPool
{
public:
    static DatabaseConnectionPool& instance()
    {
        static DatabaseConnectionPool pool;
        return pool;
    }
    
    QSqlDatabase getConnection(const QString& connectionName)
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_configLoaded) {
            loadConfig();
        }
        
        if (!m_connections.contains(connectionName) || 
            !m_connections[connectionName].isOpen()) {
            QSqlDatabase db = QSqlDatabase::addDatabase("QODBC", connectionName);
            db.setHostName(m_host);
            db.setPort(m_port);
            db.setDatabaseName(m_databaseName);
            db.setUserName(m_username);
            db.setPassword(m_password);
            db.setConnectOptions(m_options);
            
            if (!db.open()) {
                qCritical() << "Failed to open database:" << db.lastError().text();
                return QSqlDatabase();
            }
            
            m_connections[connectionName] = db;
        }
        
        return m_connections[connectionName];
    }
    
    void releaseAll()
    {
        QMutexLocker locker(&m_mutex);
        for (auto it = m_connections.begin(); it != m_connections.end(); ++it) {
            if (it->isOpen()) {
                it->close();
            }
        }
        m_connections.clear();
    }
    
private:
    DatabaseConnectionPool() { loadConfig(); }
    ~DatabaseConnectionPool() { releaseAll(); }
    
    void loadConfig()
    {
        QSettings settings(QCoreApplication::applicationDirPath() + "/config.ini", 
                          QSettings::IniFormat);
        settings.beginGroup("Database");
        m_host = settings.value("host", "127.0.0.1").toString();
        m_port = settings.value("port", 5236).toInt();
        m_databaseName = settings.value("database", "MYDAMENG").toString();
        m_username = settings.value("username", "SYSDBA").toString();
        m_password = settings.value("password", "SYSDBA").toString();
        m_options = settings.value("options", "").toString();
        settings.endGroup();
        
        m_configLoaded = true;
    }
    
    QMap<QString, QSqlDatabase> m_connections;
    QMutex m_mutex;
    QString m_host;
    int m_port;
    QString m_databaseName;
    QString m_username;
    QString m_password;
    QString m_options;
    bool m_configLoaded = false;
};

// 扩展后的数据库模型基类
namespace DCNS_DATABASE {
    
// 添加新的常量定义
const QString IDataBaseModel::LIKE_FTM(" %1 LIKE \'%%2%\' ");
const QString IDataBaseModel::BETWEEN_FTM(" %1 BETWEEN \'%2\' AND \'%3\' ");
const QString IDataBaseModel::IN_FTM(" %1 IN (%2) ");
const QString IDataBaseModel::IS_NULL_FTM(" %1 IS NULL ");
const QString IDataBaseModel::IS_NOT_NULL_FTM(" %1 IS NOT NULL ");

// 修改db()函数使用连接池
QSqlDatabase IDataBaseModel::db(const QString& connectionName)
{
    return DatabaseConnectionPool::instance().getConnection(connectionName);
}

// 1. 分页查询
void IDataBaseModel::selectPage(const QStringList& columnList, 
                                 const QString& whereStr,
                                 const QString& orderByStr,
                                 int page,
                                 int pageSize,
                                 QSqlQueryModel* sqlQueryModel,
                                 int& totalCount) const
{
    // 先查询总数
    QString countSql = QString("SELECT COUNT(*) FROM %1").arg(m_tableName);
    if (!whereStr.isEmpty()) {
        countSql += " WHERE " + whereStr;
    }
    
    QSqlQuery countQuery(db(CommonConnectionName));
    if (countQuery.exec(countSql) && countQuery.next()) {
        totalCount = countQuery.value(0).toInt();
    }
    
    // 分页查询
    int offset = (page - 1) * pageSize;
    QString limitClause = QString(" LIMIT %1 OFFSET %2").arg(pageSize).arg(offset);
    
    QString sql = QString("SELECT %1 FROM %2")
                    .arg(columnList.isEmpty() ? "*" : columnList.join(","))
                    .arg(m_tableName);
                    
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    
    if (!orderByStr.isEmpty()) {
        sql += " ORDER BY " + orderByStr;
    }
    
    sql += limitClause;
    
    qDebug().noquote() << "Page Query:" << sql;
    sqlQueryModel->setQuery(sql, db(CommonConnectionName));
}

// 2. 批量插入
bool IDataBaseModel::batchInsert(const QList<Record>& records) const
{
    if (records.isEmpty()) {
        return false;
    }
    
    QSqlDatabase database = db(CommonConnectionName);
    QSqlQuery query(database);
    
    database.transaction();
    
    try {
        QStringList columns;
        QStringList placeholders;
        
        // 获取字段列表（排除自增字段）
        for (const auto& column : getColumn()) {
            if (column == m_autoIncreaseColumn) {
                continue;
            }
            columns.append(column);
            placeholders.append("?");
        }
        
        QString sql = QString("INSERT INTO %1 (%2) VALUES (%3)")
                     .arg(m_tableName)
                     .arg(columns.join(","))
                     .arg(placeholders.join(","));
        
        query.prepare(sql);
        
        for (const auto& record : records) {
            for (const auto& column : columns) {
                query.addBindValue(record.value(column));
            }
            if (!query.exec()) {
                throw query.lastError();
            }
        }
        
        database.commit();
        return true;
    } catch (const QSqlError& error) {
        database.rollback();
        qCritical() << "Batch insert failed:" << error.text();
        return false;
    }
}

// 3. 批量更新
bool IDataBaseModel::batchUpdate(const QList<Record>& records) const
{
    if (records.isEmpty()) {
        return false;
    }
    
    QSqlDatabase database = db(CommonConnectionName);
    QSqlQuery query(database);
    
    database.transaction();
    
    try {
        QStringList updateColumns;
        QStringList whereColumns;
        
        // 获取更新字段
        for (const auto& column : getColumn()) {
            if (m_primaryKey.contains(column)) {
                whereColumns.append(column);
            } else {
                updateColumns.append(column);
            }
        }
        
        QStringList setClauses;
        for (const auto& column : updateColumns) {
            setClauses.append(QString("%1 = ?").arg(column));
        }
        
        QStringList whereClauses;
        for (const auto& column : whereColumns) {
            whereClauses.append(QString("%1 = ?").arg(column));
        }
        
        QString sql = QString("UPDATE %1 SET %2 WHERE %3")
                     .arg(m_tableName)
                     .arg(setClauses.join(","))
                     .arg(whereClauses.join(" AND "));
        
        query.prepare(sql);
        
        for (const auto& record : records) {
            for (const auto& column : updateColumns) {
                query.addBindValue(record.value(column));
            }
            for (const auto& column : whereColumns) {
                query.addBindValue(record.value(column));
            }
            if (!query.exec()) {
                throw query.lastError();
            }
        }
        
        database.commit();
        return true;
    } catch (const QSqlError& error) {
        database.rollback();
        qCritical() << "Batch update failed:" << error.text();
        return false;
    }
}

// 4. 查询是否存在
bool IDataBaseModel::exists(const QString& whereStr) const
{
    QString sql = QString("SELECT 1 FROM %1").arg(m_tableName);
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    sql += " LIMIT 1";
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql)) {
        return query.next();
    }
    return false;
}

// 5. 获取最大值
QVariant IDataBaseModel::maxValue(const QString& column, 
                                   const QString& whereStr) const
{
    QString sql = QString("SELECT MAX(%1) FROM %2").arg(column, m_tableName);
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0);
    }
    return QVariant();
}

// 6. 获取最小值
QVariant IDataBaseModel::minValue(const QString& column,
                                   const QString& whereStr) const
{
    QString sql = QString("SELECT MIN(%1) FROM %2").arg(column, m_tableName);
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0);
    }
    return QVariant();
}

// 7. 求和
QVariant IDataBaseModel::sumValue(const QString& column,
                                   const QString& whereStr) const
{
    QString sql = QString("SELECT SUM(%1) FROM %2").arg(column, m_tableName);
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0);
    }
    return QVariant();
}

// 8. 平均值
QVariant IDataBaseModel::avgValue(const QString& column,
                                   const QString& whereStr) const
{
    QString sql = QString("SELECT AVG(%1) FROM %2").arg(column, m_tableName);
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0);
    }
    return QVariant();
}

// 9. 计数
int IDataBaseModel::count(const QString& whereStr) const
{
    QString sql = QString("SELECT COUNT(*) FROM %1").arg(m_tableName);
    if (!whereStr.isEmpty()) {
        sql += " WHERE " + whereStr;
    }
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0).toInt();
    }
    return 0;
}

// 10. 模糊查询
void IDataBaseModel::fuzzySelect(const QStringList& columnList,
                                  const QString& column,
                                  const QString& keyword,
                                  QSqlQueryModel* sqlQueryModel) const
{
    QString sql = QString("SELECT %1 FROM %2 WHERE %3 LIKE ?")
                  .arg(columnList.isEmpty() ? "*" : columnList.join(","))
                  .arg(m_tableName)
                  .arg(column);
    
    QSqlQuery query(db(CommonConnectionName));
    query.prepare(sql);
    query.addBindValue("%" + keyword + "%");
    
    if (query.exec()) {
        sqlQueryModel->setQuery(std::move(query));
    }
}

// 11. 范围查询
void IDataBaseModel::rangeSelect(const QStringList& columnList,
                                  const QString& column,
                                  const QVariant& startValue,
                                  const QVariant& endValue,
                                  QSqlQueryModel* sqlQueryModel) const
{
    QString sql = QString("SELECT %1 FROM %2 WHERE %3 BETWEEN ? AND ?")
                  .arg(columnList.isEmpty() ? "*" : columnList.join(","))
                  .arg(m_tableName)
                  .arg(column);
    
    QSqlQuery query(db(CommonConnectionName));
    query.prepare(sql);
    query.addBindValue(startValue);
    query.addBindValue(endValue);
    
    if (query.exec()) {
        sqlQueryModel->setQuery(std::move(query));
    }
}

// 12. 获取最后插入的ID
QVariant IDataBaseModel::lastInsertId() const
{
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec("SELECT @@IDENTITY") && query.next()) {
        return query.value(0);
    }
    return QVariant();
}

// 13. 执行原生SQL查询
bool IDataBaseModel::executeRawQuery(const QString& sql, 
                                     QSqlQueryModel* queryModel) const
{
    if (queryModel) {
        queryModel->setQuery(sql, db(CommonConnectionName));
        return queryModel->lastError().type() == QSqlError::NoError;
    } else {
        QSqlQuery query(db(CommonConnectionName));
        return query.exec(sql);
    }
}

// 14. 获取表结构
QStringList IDataBaseModel::getTableColumns() const
{
    QStringList columns;
    QSqlDatabase database = db(CommonConnectionName);
    QSqlRecord record = database.record(m_tableName);
    
    for (int i = 0; i < record.count(); ++i) {
        columns.append(record.fieldName(i));
    }
    
    return columns;
}

// 15. 清空表
bool IDataBaseModel::truncate() const
{
    QSqlQuery query(db(CommonConnectionName));
    return query.exec(QString("TRUNCATE TABLE %1").arg(m_tableName));
}

// 16. 优化后的插入方法（防止SQL注入）
bool IDataBaseModel::safeInsert() const
{
    if (m_values.isEmpty()) {
        return false;
    }
    
    QStringList columns;
    QStringList placeholders;
    QList<QVariant> values;
    
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it) {
        if (it.key() == m_autoIncreaseColumn) {
            continue;
        }
        columns.append(it.key());
        placeholders.append("?");
        values.append(it.value());
    }
    
    QString sql = QString("INSERT INTO %1 (%2) VALUES (%3)")
                  .arg(m_tableName)
                  .arg(columns.join(","))
                  .arg(placeholders.join(","));
    
    QSqlQuery query(db(CommonConnectionName));
    query.prepare(sql);
    
    for (const auto& value : values) {
        query.addBindValue(value);
    }
    
    return query.exec();
}

// 17. 优化后的更新方法（防止SQL注入）
bool IDataBaseModel::safeUpdate() const
{
    QStringList setClauses;
    QStringList whereClauses;
    QList<QVariant> values;
    
    // 设置更新字段
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it) {
        if (m_primaryKey.contains(it.key())) {
            whereClauses.append(QString("%1 = ?").arg(it.key()));
        } else {
            setClauses.append(QString("%1 = ?").arg(it.key()));
        }
        values.append(it.value());
    }
    
    if (setClauses.isEmpty() || whereClauses.isEmpty()) {
        return false;
    }
    
    // 重新排序值：先set值，后where值
    QList<QVariant> reorderedValues;
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it) {
        if (!m_primaryKey.contains(it.key())) {
            reorderedValues.append(it.value());
        }
    }
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it) {
        if (m_primaryKey.contains(it.key())) {
            reorderedValues.append(it.value());
        }
    }
    
    QString sql = QString("UPDATE %1 SET %2 WHERE %3")
                  .arg(m_tableName)
                  .arg(setClauses.join(","))
                  .arg(whereClauses.join(" AND "));
    
    QSqlQuery query(db(CommonConnectionName));
    query.prepare(sql);
    
    for (const auto& value : reorderedValues) {
        query.addBindValue(value);
    }
    
    return query.exec();
}

// 18. 查询单个值
QVariant IDataBaseModel::querySingleValue(const QString& sql) const
{
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0);
    }
    return QVariant();
}

// 19. 获取查询结果列表
QList<QVariantList> IDataBaseModel::queryList(const QString& sql) const
{
    QList<QVariantList> result;
    QSqlQuery query(db(CommonConnectionName));
    
    if (query.exec(sql)) {
        while (query.next()) {
            QVariantList row;
            for (int i = 0; i < query.record().count(); ++i) {
                row.append(query.value(i));
            }
            result.append(row);
        }
    }
    
    return result;
}

// 20. 检查表是否存在
bool IDataBaseModel::tableExists() const
{
    QString sql = QString("SELECT COUNT(*) FROM information_schema.tables "
                          "WHERE table_name = '%1'").arg(m_tableName);
    
    QSqlQuery query(db(CommonConnectionName));
    if (query.exec(sql) && query.next()) {
        return query.value(0).toInt() > 0;
    }
    return false;
}

} // namespace DCNS_DATABASE