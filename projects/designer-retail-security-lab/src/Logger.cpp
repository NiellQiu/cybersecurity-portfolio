#include "Logger.h"
#include "Utils.h"
#include <iostream>
#include <ctime>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
    #include <direct.h>
    #define mkdir(dir, mode) _mkdir(dir)
#else
    #include <sys/stat.h>
#endif

std::ofstream Logger::logFile;
std::mutex Logger::logMutex;
bool Logger::initialized = false;

std::string Logger::getTimestamp() {
    try {
        std::time_t now = std::time(nullptr);
        std::tm ltm_buf;
        std::tm* ltm = nullptr;
        
        #ifdef _WIN32
            localtime_s(&ltm_buf, &now);
            ltm = &ltm_buf;
        #else
            ltm = std::localtime(&now);
        #endif
        
        if (!ltm) return "0000-00-00 00:00:00";
        
        std::ostringstream oss;
        oss << std::setfill('0')
            << std::setw(4) << (1900 + ltm->tm_year) << "-"
            << std::setw(2) << (1 + ltm->tm_mon) << "-"
            << std::setw(2) << ltm->tm_mday << " "
            << std::setw(2) << ltm->tm_hour << ":"
            << std::setw(2) << ltm->tm_min << ":"
            << std::setw(2) << ltm->tm_sec;
        
        return oss.str();
    } catch (...) {
        return "0000-00-00 00:00:00";
    }
}

bool Logger::init(const std::string& filename) {
    std::lock_guard<std::mutex> lock(logMutex);
    
    try {
        if (initialized) {
            return true;
        }
        
        // Create logs directory if it doesn't exist
        mkdir("logs", 0755);
        
        logFile.open(filename, std::ios::app);
        if (!logFile.is_open()) {
            UI::printWarning("Could not open log file: : " + filename);
            return false;
        }
        
        initialized = true;
        
        // Log initialization
        logFile << "\n========================================" << std::endl;
        logFile << "[" << getTimestamp() << "] INFO [System] Logger initialized" << std::endl;
        logFile << "========================================" << std::endl;
        
        return true;
        
    } catch (const std::exception& e) {
        std::cerr << "Error initializing logger: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error initializing logger" << std::endl;
        return false;
    }
}

void Logger::logError(const std::string& module, const std::string& details) {
    std::lock_guard<std::mutex> lock(logMutex);
    
    try {
        if (logFile.is_open()) {
            logFile << "[" << getTimestamp() << "] ERROR [" << module << "] " 
                    << details << std::endl;
            logFile.flush(); // Ensure immediate write
        }
        
        // Show generic error to user (don't expose SQL details)
        UI::printError("An error occurred in " + module + ". Check logs/system.log for details.");
        
    } catch (...) {
        // Can't log the error, just print to stderr
        std::cerr << "[X] Error in " << module << std::endl;
    }
}

void Logger::logWarning(const std::string& module, const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex);
    
    try {
        if (logFile.is_open()) {
            logFile << "[" << getTimestamp() << "] WARNING [" << module << "] " 
                    << message << std::endl;
            logFile.flush();
        }
    } catch (...) {
        // Ignore logging errors
    }
}

void Logger::logInfo(const std::string& module, const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex);
    
    try {
        if (logFile.is_open()) {
            logFile << "[" << getTimestamp() << "] INFO [" << module << "] " 
                    << message << std::endl;
        }
    } catch (...) {
        // Ignore logging errors
    }
}

void Logger::logDebug(const std::string& module, const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex);
    
    try {
        #ifdef _DEBUG
        if (logFile.is_open()) {
            logFile << "[" << getTimestamp() << "] DEBUG [" << module << "] " 
                    << message << std::endl;
        }
        #endif
    } catch (...) {
        // Ignore logging errors
    }
}

void Logger::close() {
    std::lock_guard<std::mutex> lock(logMutex);
    
    try {
        if (logFile.is_open()) {
            logFile << "[" << getTimestamp() << "] INFO [System] Logger shutting down" << std::endl;
            logFile << "========================================\n" << std::endl;
            logFile.close();
        }
        initialized = false;
    } catch (...) {
        // Ignore errors during shutdown
    }
}
