#include "Config.h"
#include "Utils.h"
#include <iostream>
#include <fstream>

Config* Config::instance = nullptr;

Config::Config() {
    // Set default values
    DB_HOST = "localhost";
    DB_USER = "designer_retail_app";
    DB_PASSWORD = "REPLACE_WITH_UNIQUE_LOCAL_PASSWORD";
    DB_NAME = "designer_retail_db";
    DB_PORT = 3306;
    
    SESSION_TIMEOUT_SECONDS = 120; // 2 minutes (120 seconds)
    MAX_LOGIN_ATTEMPTS = 5;
    ACCOUNT_LOCKOUT_MINUTES = 15; // 15 minutes lockout after 5 failed attempts
    REQUIRE_2FA_FOR_ADMIN = false;
    
    COMPANY_NAME = "Designer Retail Store";
    CURRENCY_SYMBOL = "$";
    DEFAULT_TAX_RATE = 6.0;
}

Config* Config::getInstance() {
    if (!instance) {
        try {
            instance = new Config();
        } catch (const std::bad_alloc& e) {
            std::cerr << "Memory allocation error creating Config instance: " 
                      << e.what() << std::endl;
            return nullptr;
        }
    }
    return instance;
}

void Config::loadConfig() {
    try {
        std::ifstream configFile("config.ini");
        if (!configFile.is_open()) {
            std::cout << "Config file not found. Using default settings." << std::endl;
            return;
        }
        
        std::string line;
        while (std::getline(configFile, line)) {
            if (line.empty() || line[0] == '#' || line[0] == ';') {
                continue; // Skip empty lines and comments
            }
            
            size_t pos = line.find('=');
            if (pos == std::string::npos) {
                continue; // Skip invalid lines
            }
            
            std::string key = line.substr(0, pos);
            std::string value = line.substr(pos + 1);
            
            // Trim whitespace
            key.erase(0, key.find_first_not_of(" \t"));
            key.erase(key.find_last_not_of(" \t") + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);
            
            settings[key] = value;
            
            // Apply settings with validation
            if (key == "DB_HOST" && !value.empty()) DB_HOST = value;
            else if (key == "DB_USER" && !value.empty()) DB_USER = value;
            else if (key == "DB_PASSWORD" && !value.empty()) DB_PASSWORD = value;
            else if (key == "DB_NAME" && !value.empty()) DB_NAME = value;
            else if (key == "DB_PORT") {
                try {
                    int port = std::stoi(value);
                    if (port > 0 && port <= 65535) {
                        DB_PORT = port;
                    }
                } catch (...) {
                    std::cerr << "Invalid DB_PORT value: " << value << std::endl;
                }
            }
            else if (key == "SESSION_TIMEOUT_SECONDS") {
                try {
                    int timeout = std::stoi(value);
                    if (timeout > 0 && timeout <= 3600) {
                        SESSION_TIMEOUT_SECONDS = timeout;
                    }
                } catch (...) {
                    std::cerr << "Invalid SESSION_TIMEOUT value: " << value << std::endl;
                }
            }
            else if (key == "MAX_LOGIN_ATTEMPTS") {
                try {
                    int attempts = std::stoi(value);
                    if (attempts > 0 && attempts <= 10) {
                        MAX_LOGIN_ATTEMPTS = attempts;
                    }
                } catch (...) {
                    std::cerr << "Invalid MAX_LOGIN_ATTEMPTS value: " << value << std::endl;
                }
            }
            else if (key == "ACCOUNT_LOCKOUT_MINUTES") {
                try {
                    int minutes = std::stoi(value);
                    if (minutes > 0 && minutes <= 60) {
                        ACCOUNT_LOCKOUT_MINUTES = minutes;
                    }
                } catch (...) {
                    std::cerr << "Invalid ACCOUNT_LOCKOUT_MINUTES value: " << value << std::endl;
                }
            }
            else if (key == "COMPANY_NAME" && !value.empty()) COMPANY_NAME = value;
            else if (key == "CURRENCY_SYMBOL" && !value.empty()) CURRENCY_SYMBOL = value;
            else if (key == "DEFAULT_TAX_RATE") {
                try {
                    double rate = std::stod(value);
                    if (rate >= 0.0 && rate <= 100.0) {
                        DEFAULT_TAX_RATE = rate;
                    }
                } catch (...) {
                    std::cerr << "Invalid DEFAULT_TAX_RATE value: " << value << std::endl;
                }
            }
        }
        
        configFile.close();
        std::cout << "Configuration loaded successfully." << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error loading config: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error loading config" << std::endl;
    }
}

void Config::saveConfig() {
    try {
        std::ofstream configFile("config.ini");
        if (!configFile.is_open()) {
            UI::printError("Cannot create config file");
            return;
        }
        
        configFile << "# Designer Retail Management System Configuration\n\n";
        configFile << "# Database Settings\n";
        configFile << "DB_HOST=" << DB_HOST << "\n";
        configFile << "DB_USER=" << DB_USER << "\n";
        configFile << "DB_PASSWORD=" << DB_PASSWORD << "\n";
        configFile << "DB_NAME=" << DB_NAME << "\n";
        configFile << "DB_PORT=" << DB_PORT << "\n\n";
        
        configFile << "# Security Settings\n";
        configFile << "SESSION_TIMEOUT_SECONDS=" << SESSION_TIMEOUT_SECONDS << "\n";
        configFile << "MAX_LOGIN_ATTEMPTS=" << MAX_LOGIN_ATTEMPTS << "\n";
        configFile << "ACCOUNT_LOCKOUT_MINUTES=" << ACCOUNT_LOCKOUT_MINUTES << "\n\n";
        
        configFile << "# System Settings\n";
        configFile << "COMPANY_NAME=" << COMPANY_NAME << "\n";
        configFile << "CURRENCY_SYMBOL=" << CURRENCY_SYMBOL << "\n";
        configFile << "DEFAULT_TAX_RATE=" << DEFAULT_TAX_RATE << "\n";
        
        configFile.close();
        std::cout << "Configuration saved successfully." << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error saving config: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error saving config" << std::endl;
    }
}

std::string Config::get(const std::string& key) {
    try {
        auto it = settings.find(key);
        if (it != settings.end()) {
            return it->second;
        }
    } catch (...) {
        std::cerr << "Error getting config value for key: " << key << std::endl;
    }
    return "";
}

void Config::set(const std::string& key, const std::string& value) {
    try {
        if (!key.empty()) {
            settings[key] = value;
        }
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error setting config: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Error setting config value" << std::endl;
    }
}
