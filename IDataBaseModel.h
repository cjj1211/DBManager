#ifndef IDATABASEMODEL_H
#define IDATABASEMODEL_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlQueryModel>
#include <QVariant>

namespace DCNS_DATABASE {

// 记录类型定义，表示数据库中的一行数据
typedef QMap<QString, QString> Record;

// 列定义类型，用于表头显示
typedef QMap<QString, QString> Column;

/**
 * @brief 数据库模型基类
 * 
 * 提供数据库的基本CRUD操作和常用查询功能
 * 使用单例连接池管理数据库连接
 * 支持参数化查询防止SQL注入
 */
class IDataBaseModel
{
public:
    // 默认构造函数
    explicit IDataBaseModel();
    
    // 带表名构造函数
    explicit IDataBaseModel(const QString& tableName);
    
    // 虚析构函数
    virtual ~IDataBaseModel() = default;
    
    /************************** 基础属性设置 **************************/
    
    /**
     * @brief 设置表名
     * @param tableName 数据库表名
     */
    void setTableName(const QString& tableName) { m_tableName = tableName; }
    
    /**
     * @brief 获取表名
     * @return 当前表名
     */
    QString getTableName() const { return m_tableName; }
    
    /**
     * @brief 设置主键列表
     * @param primaryKeys 主键字段列表
     */
    void setPrimaryKey(const QStringList& primaryKeys) { m_primaryKey = primaryKeys; }
    
    /**
     * @brief 设置自增字段名
     * @param autoIncreaseColumn 自增字段名
     */
    void setAutoIncreaseColumn(const QString& autoIncreaseColumn) { m_autoIncreaseColumn = autoIncreaseColumn; }
    
    /**
     * @brief 设置字段值
     * @param key 字段名
     * @param value 字段值
     */
    void setValue(const QString& key, const QString& value) { m_values[key] = value; }
    
    /**
     * @brief 获取字段值
     * @param key 字段名
     * @return 字段值
     */
    QString getValue(const QString& key) const { return m_values.value(key); }
    
    /**
     * @brief 获取所有字段值
     * @return 字段值映射表
     */
    Record getValues() const { return m_values; }
    
    /**
     * @brief 清空所有字段值
     */
    void clearValues() { m_values.clear(); }
    
    /************************** 核心CRUD操作 **************************/
    
    /**
     * @brief 根据主键查询单条记录
     * @return 查询成功返回true，失败返回false
     * 
     * 注意：需要先设置好主键字段的值
     */
    bool selectOne();
    
    /**
     * @brief 查询多条记录
     * @param columnList 要查询的字段列表，空列表表示查询所有字段
     * @param whereStr WHERE条件语句
     * @param orderbyStr ORDER BY排序语句
     * @param sqlQueryModel 查询结果模型
     */
    void selectMany(const QStringList& columnList, 
                    const QString& whereStr, 
                    const QString& orderbyStr, 
                    QSqlQueryModel* sqlQueryModel) const;
    
    /**
     * @brief 插入记录
     * @return 插入成功返回true，失败返回false
     * 
     * 注意：自增字段会自动忽略
     */
    bool insert() const;
    
    /**
     * @brief 更新记录
     * @return 更新成功返回true，失败返回false
     * 
     * 注意：根据主键字段进行更新
     */
    bool update() const;
    
    /**
     * @brief 删除单条记录
     * @return 删除成功返回true，失败返回false
     * 
     * 注意：根据主键字段进行删除
     */
    bool deleteOne() const;
    
    /**
     * @brief 删除多条记录
     * @return 删除成功返回true，失败返回false
     * 
     * 注意：根据设置的字段值进行条件删除
     */
    bool deleteMany() const;
    
    /************************** 新增的常用操作接口 **************************/
    
    /**
     * @brief 安全插入记录（防止SQL注入）
     * @return 插入成功返回true，失败返回false
     */
    bool safeInsert() const;
    
    /**
     * @brief 安全更新记录（防止SQL注入）
     * @return 更新成功返回true，失败返回false
     */
    bool safeUpdate() const;
    
    /**
     * @brief 批量插入记录
     * @param records 记录列表
     * @return 插入成功返回true，失败返回false
     * 
     * 注意：使用事务保证数据一致性
     */
    bool batchInsert(const QList<Record>& records) const;
    
    /**
     * @brief 批量更新记录
     * @param records 记录列表
     * @return 更新成功返回true，失败返回false
     */
    bool batchUpdate(const QList<Record>& records) const;
    
    /**
     * @brief 分页查询
     * @param columnList 要查询的字段列表
     * @param whereStr WHERE条件语句
     * @param orderByStr ORDER BY排序语句
     * @param page 页码（从1开始）
     * @param pageSize 每页记录数
     * @param sqlQueryModel 查询结果模型
     * @param totalCount 输出参数，总记录数
     */
    void selectPage(const QStringList& columnList,
                    const QString& whereStr,
                    const QString& orderByStr,
                    int page,
                    int pageSize,
                    QSqlQueryModel* sqlQueryModel,
                    int& totalCount) const;
    
    /**
     * @brief 检查记录是否存在
     * @param whereStr WHERE条件语句
     * @return 存在返回true，不存在返回false
     */
    bool exists(const QString& whereStr) const;
    
    /**
     * @brief 获取最大值
     * @param column 字段名
     * @param whereStr WHERE条件语句
     * @return 最大值
     */
    QVariant maxValue(const QString& column, const QString& whereStr = "") const;
    
    /**
     * @brief 获取最小值
     * @param column 字段名
     * @param whereStr WHERE条件语句
     * @return 最小值
     */
    QVariant minValue(const QString& column, const QString& whereStr = "") const;
    
    /**
     * @brief 求和
     * @param column 字段名
     * @param whereStr WHERE条件语句
     * @return 求和结果
     */
    QVariant sumValue(const QString& column, const QString& whereStr = "") const;
    
    /**
     * @brief 求平均值
     * @param column 字段名
     * @param whereStr WHERE条件语句
     * @return 平均值
     */
    QVariant avgValue(const QString& column, const QString& whereStr = "") const;
    
    /**
     * @brief 计数
     * @param whereStr WHERE条件语句
     * @return 记录数量
     */
    int count(const QString& whereStr = "") const;
    
    /**
     * @brief 模糊查询
     * @param columnList 要查询的字段列表
     * @param column 要模糊查询的字段名
     * @param keyword 关键词
     * @param sqlQueryModel 查询结果模型
     */
    void fuzzySelect(const QStringList& columnList,
                     const QString& column,
                     const QString& keyword,
                     QSqlQueryModel* sqlQueryModel) const;
    
    /**
     * @brief 范围查询
     * @param columnList 要查询的字段列表
     * @param column 要范围查询的字段名
     * @param startValue 起始值
     * @param endValue 结束值
     * @param sqlQueryModel 查询结果模型
     */
    void rangeSelect(const QStringList& columnList,
                     const QString& column,
                     const QVariant& startValue,
                     const QVariant& endValue,
                     QSqlQueryModel* sqlQueryModel) const;
    
    /**
     * @brief 获取最后插入的ID
     * @return 最后插入的自增ID
     */
    QVariant lastInsertId() const;
    
    /**
     * @brief 执行原生SQL查询
     * @param sql SQL语句
     * @param queryModel 查询结果模型（可选）
     * @return 执行成功返回true，失败返回false
     */
    bool executeRawQuery(const QString& sql, QSqlQueryModel* queryModel = nullptr) const;
    
    /**
     * @brief 获取表结构（字段列表）
     * @return 字段名列表
     */
    QStringList getTableColumns() const;
    
    /**
     * @brief 清空表
     * @return 清空成功返回true，失败返回false
     */
    bool truncate() const;
    
    /**
     * @brief 查询单个值
     * @param sql SQL查询语句
     * @return 查询结果
     */
    QVariant querySingleValue(const QString& sql) const;
    
    /**
     * @brief 获取查询结果列表
     * @param sql SQL查询语句
     * @return 结果列表（每行是一个QVariantList）
     */
    QList<QVariantList> queryList(const QString& sql) const;
    
    /**
     * @brief 检查表是否存在
     * @return 存在返回true，不存在返回false
     */
    bool tableExists() const;
    
    /**
     * @brief 通过ID获取指定字段值
     * @param idNum ID值
     * @param colName 字段名
     * @param isDict 是否为字典字段（需要从字典表转换）
     * @return 字段值
     */
    QString getItemValue(const QString& idNum, const QString& colName, bool isDict = false);
    
    /**
     * @brief 设置查询模型的表头
     * @param queryModel 查询模型
     * @param columns 列定义映射
     * @param columnList 字段列表（为空则使用columns的所有键）
     */
    static void setQueryModelHeader(QSqlQueryModel* queryModel, 
                                   const Column& columns, 
                                   const QStringList& columnList = QStringList());
    
    /************************** 虚函数（子类需要实现） **************************/
    
    /**
     * @brief 获取默认查询字段字符串
     * @return 字段字符串（如："*"或"id,name,age"）
     */
    virtual const QString& getColumnStr() const;
    
    /**
     * @brief 获取所有字段列表
     * @return 字段名列表
     */
    virtual const QList<QString>& getColumn() const;
    
protected:
    // 表名
    QString m_tableName;
    // 字段值映射
    Record m_values;
    // 主键字段列表
    QStringList m_primaryKey;
    // 自增字段名
    QString m_autoIncreaseColumn;
    
    // SQL格式化字符串常量
    static const QString EQUAL_FTM;      // 等于条件
    static const QString WHERE_FTM;      // WHERE条件
    static const QString VALUE_FTM;      // 值格式化
    static const QString LIKE_FTM;       // LIKE条件
    static const QString BETWEEN_FTM;    // BETWEEN条件
    static const QString IN_FTM;         // IN条件
    static const QString IS_NULL_FTM;    // IS NULL条件
    static const QString IS_NOT_NULL_FTM;// IS NOT NULL条件
    
    // 连接名常量
    static const QString LogConnectionName;     // 日志数据库连接名
    static const QString CommonConnectionName;  // 普通数据库连接名
    
    /**
     * @brief 获取数据库连接
     * @param connectionName 连接名
     * @return 数据库连接对象
     */
    static QSqlDatabase db(const QString& connectionName);
    
private:
    // 以下方法已过时，保留为了向后兼容
    bool insertData(QStringList list, QStringList listV) const;
    bool updateWhere(const QStringList& fields, const QString& where) const;
};

} // namespace DCNS_DATABASE

#endif // IDATABASEMODEL_H