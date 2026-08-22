#ifndef AI_FORECASTING_H
#define AI_FORECASTING_H

#include "Product.h"
#include "Database.h"
#include "User.h"
#include <vector>
#include <map>
#include <memory>

// AI forecasting - predicts demand, suggests reorder quantities

struct ForecastResult {
    int productId;
    std::string productName;
    int currentStock;
    int predictedDemand7Days;
    int predictedDemand30Days;
    int recommendedOrderQuantity;
    std::string urgency; // "CRITICAL", "HIGH", "MEDIUM", "LOW"
    double confidenceScore;
    
    ForecastResult() : productId(0), currentStock(0), predictedDemand7Days(0),
                      predictedDemand30Days(0), recommendedOrderQuantity(0),
                      confidenceScore(0.0) {}
};

struct SeasonalPattern {
    double januaryIndex;
    double februaryIndex;
    double marchIndex;
    double aprilIndex;
    double mayIndex;
    double juneIndex;
    double julyIndex;
    double augustIndex;
    double septemberIndex;
    double octoberIndex;
    double novemberIndex;
    double decemberIndex;
    
    SeasonalPattern() {
        januaryIndex = februaryIndex = marchIndex = aprilIndex = 1.0;
        mayIndex = juneIndex = julyIndex = augustIndex = 1.0;
        septemberIndex = octoberIndex = novemberIndex = decemberIndex = 1.0;
    }
};

class AIForecasting {
private:
    Database* db;
    User* currentUser;
    
    // Sales history: product_id -> list of (date, quantity)
    std::map<int, std::vector<std::pair<std::string, int>>> salesHistory;
    
    // Seasonal patterns per product
    std::map<int, SeasonalPattern> seasonalPatterns;
    
    // Calculate moving average
    double calculateMovingAverage(const std::vector<int>& data, int window);
    
    // Calculate exponential moving average
    double calculateEMA(const std::vector<int>& data, double alpha = 0.3);
    
    // Figure out if trend is up/down/stable
    std::string detectTrend(const std::vector<int>& data);
    
    // Get seasonal factor for a month
    double calculateSeasonalIndex(int productId, int month);
    
    // Load past sales data
    bool loadSalesHistory(int days = 90);
    
    // Check if product has seasonal patterns
    bool detectSeasonality(int productId);
    
public:
    AIForecasting(User* user);
    ~AIForecasting();
    
    // Predict demand for next N days
    ForecastResult forecastDemand(int productId, int days = 30);
    
    // Get reorder suggestions for all products
    std::vector<ForecastResult> getReorderRecommendations();
    
    // Get urgent stock alerts
    std::vector<ForecastResult> getCriticalStockAlerts();
    
    // Predict when product will run out
    std::string predictStockoutDate(int productId);
    
    // Calculate optimal order quantity (EOQ formula)
    int calculateOptimalOrderQty(int productId, double annualDemand, 
                                 double orderCost, double holdingCost);
    
    // Train the model with past data
    bool trainModel();
    
    // Show forecast results
    void displayForecast(const std::vector<ForecastResult>& forecasts);
};

#endif // AI_FORECASTING_H
