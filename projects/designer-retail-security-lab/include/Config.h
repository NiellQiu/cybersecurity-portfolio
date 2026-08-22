#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <map>

// Loads and saves config settings
class Config {
private:
    std::map<std::string, std::string> settings;
    static Config* instance;
    
    Config();
    
public:
    static Config* getInstance();
    
    // Database settings
    std::string DB_HOST;
    std::string DB_USER;
    std::string DB_PASSWORD;
    std::string DB_NAME;
    int DB_PORT;
    
    // Security settings
    int SESSION_TIMEOUT_SECONDS;
    int MAX_LOGIN_ATTEMPTS;
    int ACCOUNT_LOCKOUT_MINUTES;
    bool REQUIRE_2FA_FOR_ADMIN;
    
    // System settings
    std::string COMPANY_NAME;
    std::string CURRENCY_SYMBOL;
    double DEFAULT_TAX_RATE;
    
    // Load config from file (or use defaults if file missing)
    void loadConfig();
    
    // Save config to file
    void saveConfig();
    
    // Get a config value
    std::string get(const std::string& key);
    
    // Set a config value
    void set(const std::string& key, const std::string& value);
};

#endif // CONFIG_H
