#include "AIForecasting.h"
#include "Utils.h"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

AIForecasting::AIForecasting(User* user) : currentUser(user) {
    db = Database::getInstance();
    trainModel();
}

AIForecasting::~AIForecasting() {
    // Nothing to delete
}

double AIForecasting::calculateMovingAverage(const std::vector<int>& data, int window) {
    if (data.empty() || window <= 0) return 0.0;
    
    int n = std::min(window, static_cast<int>(data.size()));
    double sum = 0.0;
    
    for (int i = static_cast<int>(data.size()) - n; i < static_cast<int>(data.size()); i++) {
        sum += data[i];
    }
    
    return sum / n;
}

double AIForecasting::calculateEMA(const std::vector<int>& data, double alpha) {
    if (data.empty()) return 0.0;
    if (data.size() == 1) return data[0];
    
    double ema = data[0];
    for (int i = 1; i < static_cast<int>(data.size()); i++) {
        ema = alpha * data[i] + (1 - alpha) * ema;
    }
    
    return ema;
}

std::string AIForecasting::detectTrend(const std::vector<int>& data) {
    if (data.size() < 2) return "STABLE";
    
    // Calculate linear trend
    double sumX = 0, sumY = 0, sumXY = 0, sumX2 = 0;
    size_t n = data.size();
    
    for (int i = 0; i < n; i++) {
        sumX += i;
        sumY += data[i];
        sumXY += i * data[i];
        sumX2 += i * i;
    }
    
    double denominator = (n * sumX2 - sumX * sumX);
    if (std::abs(denominator) < 1e-10) {
        // All x values are the same, trend is stable
        return "STABLE";
    }
    
    double slope = (n * sumXY - sumX * sumY) / denominator;
    
    if (slope > 0.1) return "INCREASING";
    if (slope < -0.1) return "DECREASING";
    return "STABLE";
}

double AIForecasting::calculateSeasonalIndex(int productId, int month) {
    // Basic seasonal factors (would use real data in production)
    // Holiday season (Nov-Dec) usually higher for retail
    
    std::map<int, double> seasonalFactors = {
        {1, 0.9}, {2, 0.85}, {3, 0.95}, {4, 1.0},
        {5, 0.95}, {6, 0.9}, {7, 0.85}, {8, 0.9},
        {9, 1.0}, {10, 1.1}, {11, 1.3}, {12, 1.4}
    };
    
    // Validate month range
    if (month < 1 || month > 12) {
        return 1.0; // Default neutral factor for invalid months
    }
    
    return seasonalFactors[month];
}

bool AIForecasting::loadSalesHistory(int days) {
    try {
        std::string query = 
            "SELECT si.product_id, DATE(s.created_at) as sale_date, "
            "       SUM(si.quantity) as daily_quantity "
            "FROM sale_items si "
            "JOIN sales s ON si.sale_id = s.sale_id "
            "WHERE s.created_at >= DATE_SUB(NOW(), INTERVAL ? DAY) "
            "  AND s.sale_status = 'COMPLETED' "
            "GROUP BY si.product_id, DATE(s.created_at) "
            "ORDER BY si.product_id, sale_date";
        
        auto stmt = db->prepareStatement(query);
        stmt->setInt(1, days);
        auto result = stmt->executeQuery();
        
        while (result && result->next()) {
            int productId = result->getInt("product_id");
            std::string date = result->isNull("sale_date") ? "" : result->getString("sale_date");
            int quantity = result->isNull("daily_quantity") ? 0 : result->getInt("daily_quantity");
            
            if (!date.empty() && quantity >= 0) {
                salesHistory[productId].push_back({date, quantity});
            }
        }
        
        return !salesHistory.empty();
        
    } catch (sql::SQLException& e) {
        std::cerr << "Error loading sales history: " << e.what() << std::endl;
        return false;
    }
}

bool AIForecasting::detectSeasonality(int productId) {
    // Basic seasonality check (would use FFT in real system)
    return true; // Assume seasonality exists
}

ForecastResult AIForecasting::forecastDemand(int productId, int days) {
    ForecastResult forecast;
    forecast.productId = productId;
    
    try {
        // Get product info
        std::string query = "SELECT product_name, stock_quantity FROM products WHERE product_id = ?";
        auto stmt = db->prepareStatement(query);
        stmt->setInt(1, productId);
        auto result = stmt->executeQuery();
        
        if (result && result->next()) {
            forecast.productName = result->isNull("product_name") ? "Unknown Product" : result->getString("product_name");
            forecast.currentStock = result->isNull("stock_quantity") ? 0 : result->getInt("stock_quantity");
        } else {
            // Product not found
            forecast.productName = "Product Not Found";
            forecast.currentStock = 0;
        }
        
        // Get sales history from AI view
        std::vector<int> dailySales;
        if (salesHistory.find(productId) != salesHistory.end()) {
            for (const auto& sale : salesHistory[productId]) {
                dailySales.push_back(sale.second);
            }
        }
        
        if (dailySales.empty()) {
            // No historical data, use conservative estimate
            forecast.predictedDemand7Days = 5;
            forecast.predictedDemand30Days = 20;
            forecast.confidenceScore = 0.3;
        } else {
            // Calculate moving average and exponential smoothing
            double ma7 = calculateMovingAverage(dailySales, 7);
            double ema = calculateEMA(dailySales, 0.3);
            
            // Predict demand
            double avgDailyDemand = (ma7 + ema) / 2.0;
            forecast.predictedDemand7Days = static_cast<int>(std::ceil(avgDailyDemand * 7));
            forecast.predictedDemand30Days = static_cast<int>(std::ceil(avgDailyDemand * 30));
            
            // Confidence based on data availability and quality
            // More data points = higher confidence
            // If we have at least 30 days of sales data, that's considered good coverage
            int dataPoints = static_cast<int>(dailySales.size());
            if (dataPoints >= 60) {
                // 60+ days of data = excellent (85-95%)
                forecast.confidenceScore = 0.85 + (std::min(10, dataPoints - 60) / 100.0);
            } else if (dataPoints >= 30) {
                // 30-59 days = good (60-85%)
                forecast.confidenceScore = 0.60 + ((dataPoints - 30) / 100.0);
            } else if (dataPoints >= 15) {
                // 15-29 days = moderate (40-60%)
                forecast.confidenceScore = 0.40 + ((dataPoints - 15) / 100.0);
            } else {
                // Less than 15 days = low confidence (30-40%)
                forecast.confidenceScore = 0.30 + ((dataPoints / 15.0) * 0.10);
            }
            // Ensure within bounds
            forecast.confidenceScore = std::max(0.3, std::min(0.95, forecast.confidenceScore));
        }
        
        // Calculate recommended order quantity
        int leadTimeDemand = forecast.predictedDemand7Days; // Assume 7-day lead time
        int safetyStock = static_cast<int>(std::ceil(leadTimeDemand * 0.5)); // 50% safety stock
        forecast.recommendedOrderQuantity = std::max(0, 
            leadTimeDemand + safetyStock - forecast.currentStock);
        
        // Determine urgency
        if (forecast.currentStock <= 0) {
            forecast.urgency = "CRITICAL";
        } else if (forecast.currentStock < forecast.predictedDemand7Days) {
            forecast.urgency = "HIGH";
        } else if (forecast.currentStock < forecast.predictedDemand30Days) {
            forecast.urgency = "MEDIUM";
        } else {
            forecast.urgency = "LOW";
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Error forecasting demand: " << e.what() << std::endl;
    }
    
    return forecast;
}

std::vector<ForecastResult> AIForecasting::getReorderRecommendations() {
    std::vector<ForecastResult> recommendations;
    
    try {
        // Get all active products
        std::string query = "SELECT product_id FROM products WHERE is_active = TRUE";
        auto result = db->executeQuery(query);
        
        if (result) {
            while (result->next()) {
                int productId = result->getInt("product_id");
                ForecastResult forecast = forecastDemand(productId, 30);
                
                // Only include if reorder is needed
                if (forecast.recommendedOrderQuantity > 0) {
                    recommendations.push_back(forecast);
                }
            }
        }
        
        // Sort by urgency and quantity needed
        std::sort(recommendations.begin(), recommendations.end(),
                 [](const ForecastResult& a, const ForecastResult& b) {
                     std::map<std::string, int> urgencyPriority = {
                         {"CRITICAL", 4}, {"HIGH", 3}, {"MEDIUM", 2}, {"LOW", 1}
                     };
                     if (urgencyPriority[a.urgency] != urgencyPriority[b.urgency]) {
                         return urgencyPriority[a.urgency] > urgencyPriority[b.urgency];
                     }
                     return a.recommendedOrderQuantity > b.recommendedOrderQuantity;
                 });
        
    } catch (sql::SQLException& e) {
        std::cerr << "Error getting reorder recommendations: " << e.what() << std::endl;
    }
    
    return recommendations;
}

std::vector<ForecastResult> AIForecasting::getCriticalStockAlerts() {
    std::vector<ForecastResult> alerts;
    
    auto allRecommendations = getReorderRecommendations();
    
    for (const auto& forecast : allRecommendations) {
        if (forecast.urgency == "CRITICAL" || forecast.urgency == "HIGH") {
            alerts.push_back(forecast);
        }
    }
    
    return alerts;
}

std::string AIForecasting::predictStockoutDate(int productId) {
    try {
        ForecastResult forecast = forecastDemand(productId, 30);
        
        if (forecast.currentStock <= 0) {
            return "OUT OF STOCK NOW";
        }
        
        if (forecast.predictedDemand7Days <= 0) {
            return "No stockout predicted (no demand)";
        }
        
        double avgDailyDemand = forecast.predictedDemand7Days / 7.0;
        if (avgDailyDemand <= 0) {
            return "No stockout predicted (no demand)";
        }
        int daysUntilStockout = static_cast<int>(forecast.currentStock / avgDailyDemand);
        
        if (daysUntilStockout <= 0) {
            return "OUT OF STOCK NOW";
        } else if (daysUntilStockout < 7) {
            return "Within " + std::to_string(daysUntilStockout) + " days (URGENT!)";
        } else if (daysUntilStockout < 30) {
            return "Within " + std::to_string(daysUntilStockout) + " days";
        } else {
            return "More than 30 days (SAFE)";
        }
        
    } catch (const std::exception&) {
        return "Unable to predict";
    }
}

int AIForecasting::calculateOptimalOrderQty(int productId, double annualDemand,
                                             double orderCost, double holdingCost) {
    // Economic Order Quantity (EOQ) formula
    // EOQ = sqrt((2 * D * S) / H)
    // D = annual demand, S = order cost, H = holding cost per unit per year
    
    if (holdingCost <= 0) return 0;
    
    double eoq = std::sqrt((2.0 * annualDemand * orderCost) / holdingCost);
    return static_cast<int>(std::ceil(eoq));
}

bool AIForecasting::trainModel() {
    try {
        std::cout << "Training AI forecasting model..." << std::endl;
        
        bool salesLoaded = loadSalesHistory(90); // 90 days of history
        
        if (salesLoaded) {
            UI::printSuccess("AI forecasting model trained successfully!");
            UI::printInfo("Products with sales history: " + std::to_string(salesHistory.size()));
            return true;
        } else {
            UI::printWarning("AI forecasting model: No historical sales data found");
            return true; // Still allow to continue
        }
        
    } catch (std::exception& e) {
        std::cerr << "Error training forecasting model: " << e.what() << std::endl;
        return true; // Still allow to continue
    }
}

void AIForecasting::displayForecast(const std::vector<ForecastResult>& forecasts) {
    if (forecasts.empty()) {
        UI::printWarning("No forecast data available.");
        return;
    }
    
    UI::printHeader("[AI] INVENTORY FORECAST", 80);
    std::cout << "\n";
    
    for (const auto& forecast : forecasts) {
        std::string urgencyColor;
        std::string urgencyPrefix;
        if (forecast.urgency == "CRITICAL") {
            urgencyPrefix = "CRITICAL: ";
            urgencyColor = UI::COLOR_BRIGHT_RED + UI::COLOR_BOLD;
        } else if (forecast.urgency == "HIGH") {
            urgencyPrefix = "HIGH: ";
            urgencyColor = UI::COLOR_BRIGHT_RED;
        } else if (forecast.urgency == "MEDIUM") {
            urgencyPrefix = "MEDIUM: ";
            urgencyColor = UI::COLOR_BRIGHT_YELLOW;
        } else {
            urgencyPrefix = "LOW: ";
            urgencyColor = UI::COLOR_BRIGHT_GREEN;
        }
        
        UI::printSectionHeader(urgencyPrefix + forecast.productName, "");
        UI::printCentered("Product ID: " + std::to_string(forecast.productId), UI::COLOR_BRIGHT_CYAN);
        UI::printCentered("Current Stock: " + std::to_string(forecast.currentStock) + " units", UI::COLOR_BRIGHT_WHITE);
        UI::printCentered("Predicted Demand (7 days): " + std::to_string(forecast.predictedDemand7Days) + " units", UI::COLOR_BRIGHT_CYAN);
        UI::printCentered("Predicted Demand (30 days): " + std::to_string(forecast.predictedDemand30Days) + " units", UI::COLOR_BRIGHT_CYAN);
        
        std::ostringstream oss;
        oss << "Recommended Order: " << forecast.recommendedOrderQuantity << " units";
        if (forecast.urgency == "CRITICAL" || forecast.urgency == "HIGH") {
            UI::printError(oss.str());
        } else if (forecast.urgency == "MEDIUM") {
            UI::printWarning(oss.str());
        } else {
            UI::printSuccess(oss.str());
        }
        
        UI::printCentered("Urgency: " + forecast.urgency, urgencyColor);
        
        oss.str("");
        oss << "Confidence: " << std::fixed << std::setprecision(1) << (forecast.confidenceScore * 100.0) << "%";
        UI::printCentered(oss.str(), UI::COLOR_BRIGHT_WHITE);
        
        // Add formula remarks
        std::cout << "\n";
        UI::printInfo("CALCULATION METHOD:");
        UI::printCentered("Formula: avgDailyDemand = (MA7 + EMA) / 2");
        UI::printCentered("MA7 = 7-day Moving Average, EMA = Exponential Moving Average (α=0.3)");
        UI::printCentered("7-day Demand = avgDailyDemand × 7");
        UI::printCentered("30-day Demand = avgDailyDemand × 30");
        UI::printCentered("Recommended Order = (7-day Demand + Safety Stock) - Current Stock");
        UI::printCentered("Safety Stock = 7-day Demand × 50% (assumes 7-day lead time)");
        UI::printInfo("DATA SOURCE: Last 90 days of sales history from ai_sales_history view");
        std::cout << "\n";
    }
    
    UI::printLine('=', 80);
}
