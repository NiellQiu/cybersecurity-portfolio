#ifndef DATABASE_H
#define DATABASE_H

#include <mysql_driver.h>
#include <mysql_connection.h>
#include <cppconn/statement.h>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <cppconn/exception.h>
#include <memory>
#include <string>
#include <mutex>

// Singleton database connection manager
// Manages MySQL connections, transactions, and prepared statements
class Database {
private:
    static std::unique_ptr<Database> instance;
    static std::mutex mutex_;
    
    sql::mysql::MySQL_Driver* driver;
    std::unique_ptr<sql::Connection> connection;
    
    std::string host;
    std::string user;
    std::string password;
    std::string database;
    int port;
    
    // Private constructor for singleton pattern
    Database();
    
    // Prevent copying
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    
public:
    ~Database();
    
    // Get singleton instance
    static Database* getInstance();
    
    // Establish connection to MySQL database
    bool connect(const std::string& host, const std::string& user, 
                 const std::string& password, const std::string& database, 
                 int port = 3306);
    
    // Reconnect if connection was lost
    bool reconnect();
    
    // Check connection status
    bool isConnected();
    
    // Get raw connection object
    sql::Connection* getConnection();
    
    // Execute SELECT query and return result set
    std::unique_ptr<sql::ResultSet> executeQuery(const std::string& query);
    
    // Execute INSERT/UPDATE/DELETE and return affected rows
    int executeUpdate(const std::string& query);
    
    // Create prepared statement for parameterized queries
    std::unique_ptr<sql::PreparedStatement> prepareStatement(const std::string& query);
    
    // Begin database transaction
    void beginTransaction();
    
    // Commit current transaction
    void commit();
    
    // Rollback current transaction
    void rollback();
    
    // Escape string to prevent SQL injection
    std::string escapeString(const std::string& str);
};

#endif // DATABASE_H
