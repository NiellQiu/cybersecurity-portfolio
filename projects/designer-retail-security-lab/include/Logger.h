#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <fstream>
#include <mutex>

/**
 * Centralized Logging System
 * Provides secure error logging without exposing sensitive details to users
 */
class Logger {
private:
    static std::ofstream logFile;
    static std::mutex logMutex;
    static bool initialized;
    
    /**
     * Get current timestamp string
     */
    static std::string getTimestamp();
    
public:
    /**
     * Initialize logger with log file path
     * Creates logs directory if it doesn't exist
     */
    static bool init(const std::string& filename = "logs/system.log");
    
    /**
     * Log error (detailed info saved to file, generic message to user)
     */
    static void logError(const std::string& module, const std::string& details);
    
    /**
     * Log warning
     */
    static void logWarning(const std::string& module, const std::string& message);
    
    /**
     * Log info
     */
    static void logInfo(const std::string& module, const std::string& message);
    
    /**
     * Log debug (only in debug builds)
     */
    static void logDebug(const std::string& module, const std::string& message);
    
    /**
     * Close log file
     */
    static void close();
};

#endif // LOGGER_H
