#include "Database.h"
#include "Utils.h"
#include <iostream>
#include <stdexcept>

std::unique_ptr<Database> Database::instance = nullptr;
std::mutex Database::mutex_;

Database::Database() : driver(nullptr), connection(nullptr), port(3306) {
}

Database::~Database() {
    try {
        // IMPORTANT: In Release mode, MySQL driver may be destroyed before this destructor
        // So we use reset() instead of close() to avoid accessing potentially invalid driver
        if (connection) {
            // Just reset the connection pointer without calling close()
            // This avoids accessing the MySQL driver which may already be destroyed
            connection.reset();
        }
    } catch (...) {
        // Suppress all exceptions in destructor to prevent terminate()
    }
}

Database* Database::getInstance() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!instance) {
        try {
            instance.reset(new Database());
        } catch (const std::bad_alloc& e) {
            std::cerr << "Memory allocation error creating Database instance: " 
                      << e.what() << std::endl;
            return nullptr;
        }
    }
    return instance.get();
}

bool Database::connect(const std::string& h, const std::string& u, 
                      const std::string& p, const std::string& d, int pt) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        // Store connection parameters
        host = h;
        user = u;
        password = p;
        database = d;
        port = pt;
        
        // Get MySQL driver instance
        driver = sql::mysql::get_mysql_driver_instance();
        if (!driver) {
            UI::printError("Failed to get MySQL driver instance");
            return false;
        }
        
        // Connect with the dedicated local application account from config.ini.
        // Provision a unique password locally; never commit it to the repository.
        std::string url = "tcp://" + host + ":" + std::to_string(port);
        connection.reset(driver->connect(url, user, password));
        
        if (!connection) {
            UI::printError("Connection failed");
            return false;
        }
        
        // Set database schema
        connection->setSchema(database);
        
        std::cout << "Successfully connected to database: " << database << std::endl;
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database Connection Error: " << e.what() << std::endl;
        std::cerr << "Error Code: " << e.getErrorCode() << std::endl;
        
        if (e.getErrorCode() == 2059) {
            std::cerr << "\n?? DLL MISSING! Copy XAMPP DLLs to your output folder!" << std::endl;
            std::cerr << "From: C:\\xampp\\mysql\\bin\\*.dll" << std::endl;
            std::cerr << "To: Your x64\\Release\\ folder" << std::endl;
        } else if (e.getErrorCode() == 2003) {
            std::cerr << "XAMPP MySQL not running!" << std::endl;
        } else if (e.getErrorCode() == 1049) {
            std::cerr << "Database not found - Import SQL files!" << std::endl;
        }
        
        return false;
    } catch (...) {
        std::cerr << "Unknown database error" << std::endl;
        return false;
    }
}

bool Database::reconnect() {
    try {
        // Close existing connection (connect() will handle locking)
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (connection) {
                connection->close();
            }
        }
        
        // Call connect which has its own mutex lock
        return connect(host, user, password, database, port);
        
    } catch (sql::SQLException& e) {
        std::cerr << "Reconnection error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error during reconnection" << std::endl;
        return false;
    }
}

bool Database::isConnected() {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (!connection) {
            return false;
        }
        
        // Protect against accessing connection during shutdown
        try {
            return !connection->isClosed();
        } catch (...) {
            // If isClosed() fails (e.g., driver destroyed), assume disconnected
            return false;
        }
        
    } catch (...) {
        return false;
    }
}

sql::Connection* Database::getConnection() {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (!connection) {
            UI::printError("Database not connected");
            return nullptr;
        }
        
        // Protect against accessing connection during shutdown
        try {
            if (connection->isClosed()) {
                UI::printError("Database connection closed");
                return nullptr;
            }
        } catch (...) {
            // If isClosed() fails (e.g., driver destroyed), return nullptr
            return nullptr;
        }
        
        return connection.get();
    } catch (...) {
        return nullptr;
    }
}

std::unique_ptr<sql::ResultSet> Database::executeQuery(const std::string& query) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        // Check connection without calling isConnected() to avoid deadlock
        if (!connection || connection->isClosed()) {
            UI::printError("Cannot execute query - not connected");
            return nullptr;
        }
        
        if (query.empty()) {
            UI::printError("Query cannot be empty");
            return nullptr;
        }
        
        std::unique_ptr<sql::Statement> stmt(connection->createStatement());
        if (!stmt) {
            UI::printError("Failed to create statement");
            return nullptr;
        }
        
        std::unique_ptr<sql::ResultSet> res(stmt->executeQuery(query));
        return res;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Query execution error: " << e.what() << std::endl;
        std::cerr << "Query: " << query << std::endl;
        return nullptr;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error during query: " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        std::cerr << "Unknown error executing query" << std::endl;
        return nullptr;
    }
}

int Database::executeUpdate(const std::string& query) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        // Check connection without calling isConnected() to avoid deadlock
        if (!connection || connection->isClosed()) {
            UI::printError("Cannot execute update - not connected");
            return -1;
        }
        
        if (query.empty()) {
            UI::printError("Query cannot be empty");
            return -1;
        }
        
        std::unique_ptr<sql::Statement> stmt(connection->createStatement());
        if (!stmt) {
            UI::printError("Failed to create statement");
            return -1;
        }
        
        int result = stmt->executeUpdate(query);
        return result;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Update execution error: " << e.what() << std::endl;
        std::cerr << "Query: " << query << std::endl;
        return -1;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error during update: " << e.what() << std::endl;
        return -1;
    } catch (...) {
        std::cerr << "Unknown error executing update" << std::endl;
        return -1;
    }
}

std::unique_ptr<sql::PreparedStatement> Database::prepareStatement(const std::string& query) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        // Check connection without calling isConnected() to avoid deadlock
        if (!connection || connection->isClosed()) {
            UI::printError("Cannot prepare statement - not connected");
            return nullptr;
        }
        
        if (query.empty()) {
            UI::printError("Query cannot be empty");
            return nullptr;
        }
        
        std::unique_ptr<sql::PreparedStatement> pstmt(connection->prepareStatement(query));
        return pstmt;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Prepare statement error: " << e.what() << std::endl;
        std::cerr << "Query: " << query << std::endl;
        return nullptr;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error preparing statement: " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        std::cerr << "Unknown error preparing statement" << std::endl;
        return nullptr;
    }
}

void Database::beginTransaction() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        if (connection && !connection->isClosed()) {
            connection->setAutoCommit(false);
        }
    } catch (sql::SQLException& e) {
        std::cerr << "Error beginning transaction: " << e.what() << std::endl;
        throw;
    } catch (...) {
        std::cerr << "Unknown error beginning transaction" << std::endl;
        throw;
    }
}

void Database::commit() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        if (connection && !connection->isClosed()) {
            connection->commit();
            connection->setAutoCommit(true);
        }
    } catch (sql::SQLException& e) {
        std::cerr << "Error committing transaction: " << e.what() << std::endl;
        throw;
    } catch (...) {
        std::cerr << "Unknown error committing transaction" << std::endl;
        throw;
    }
}

void Database::rollback() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    try {
        if (connection && !connection->isClosed()) {
            connection->rollback();
            connection->setAutoCommit(true);
        }
    } catch (sql::SQLException& e) {
        std::cerr << "Error rolling back transaction: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error rolling back transaction" << std::endl;
    }
}

std::string Database::escapeString(const std::string& str) {
    std::string escaped;
    escaped.reserve(str.length() * 2); // Prevent reallocation
    
    try {
        for (char c : str) {
            switch (c) {
                case '\0': escaped += "\\0"; break;
                case '\n': escaped += "\\n"; break;
                case '\r': escaped += "\\r"; break;
                case '\\': escaped += "\\\\"; break;
                case '\'': escaped += "\\'"; break;
                case '\"': escaped += "\\\""; break;
                case '\x1a': escaped += "\\Z"; break;
                default: escaped += c; break;
            }
        }
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error escaping string: " << e.what() << std::endl;
        return str; // Return original on error
    }
    
    return escaped;
}
