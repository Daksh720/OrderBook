#include <iostream>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <thread>
#include <chrono>
#include <iomanip>
#include <ctime>
#include <sstream>
#include "MatchingBook.h"

size_t CurlWriteToString(void *contents, size_t size, size_t nmemb, std::string *userp) {
    size_t totalSize = size * nmemb;
    userp->append((char *) contents, totalSize);
    return totalSize;
}

std::string HttpGetDepthJson(const std::string &symbol, int limit = 20) {
    CURL *curl;
    CURLcode res;
    std::string readBuffer;

    curl = curl_easy_init();
    if (curl) {
        std::string url =
                "https://api.binance.com/api/v3/depth?symbol=" + symbol + "&limit=" + std::to_string(limit);

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteToString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

        res = curl_easy_perform(curl);

        if (res != CURLE_OK) {
            std::cerr << "curl_easy_perform() failed: " << curl_easy_strerror(res) << std::endl;
        }

        curl_easy_cleanup(curl);
    }

    return readBuffer;
}

DepthRebuildMsg ParseRestDepthJson(const std::string &jsonStr) {
    auto json = nlohmann::json::parse(jsonStr);

    DepthRebuildMsg snapshot;
    snapshot.timestamp = std::chrono::system_clock::now();
    snapshot.sequenceNumber = json["lastUpdateId"];

    for (const auto &bid: json["bids"]) {
        DepthPriceRow row;
        row.price = static_cast<Price>(std::stod(bid[0].get<std::string>()) * 100);
        row.quantity = static_cast<Quantity>(std::stod(bid[1].get<std::string>()) * 100);
        row.orderCount = 1;
        snapshot.bids.push_back(row);
    }

    for (const auto &ask: json["asks"]) {
        DepthPriceRow row;
        row.price = static_cast<Price>(std::stod(ask[0].get<std::string>()) * 100);
        row.quantity = static_cast<Quantity>(std::stod(ask[1].get<std::string>()) * 100);
        row.orderCount = 1;
        snapshot.asks.push_back(row);
    }

    return snapshot;
}

std::string FormatTimestamp(const std::chrono::system_clock::time_point &tp) {
    auto time = std::chrono::system_clock::to_time_t(tp);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

void PrintDepthTable(const MatchingBook &book, const std::string &symbol, int levels = 10) {
    auto infos = book.AggregatedLevels();
    const auto &bids = infos.GetBids();
    const auto &asks = infos.GetAsks();

#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif

    auto now = std::chrono::system_clock::now();

    std::cout << "========================================\n";
    std::cout << "  DEPTH VIEW: " << symbol << "\n";
    std::cout << "  " << FormatTimestamp(now) << "\n";
    std::cout << "========================================\n\n";

    std::cout << std::setw(15) << "BID QTY" << " | "
            << std::setw(12) << "BID PRICE" << " | "
            << std::setw(12) << "ASK PRICE" << " | "
            << std::setw(15) << "ASK QTY" << "\n";
    std::cout << std::string(65, '-') << "\n";

    int maxLevels = std::max(std::min((int) bids.size(), levels),
                             std::min((int) asks.size(), levels));

    for (int i = 0; i < maxLevels; ++i) {
        if (i < bids.size()) {
            std::cout << std::setw(15) << std::fixed << std::setprecision(2)
                    << bids[i].quantity_ / 100.0 << " | "
                    << std::setw(12) << std::fixed << std::setprecision(2)
                    << bids[i].price_ / 100.0 << " | ";
        } else {
            std::cout << std::setw(15) << "-" << " | "
                    << std::setw(12) << "-" << " | ";
        }

        if (i < asks.size()) {
            std::cout << std::setw(12) << std::fixed << std::setprecision(2)
                    << asks[i].price_ / 100.0 << " | "
                    << std::setw(15) << std::fixed << std::setprecision(2)
                    << asks[i].quantity_ / 100.0 << "\n";
        } else {
            std::cout << std::setw(12) << "-" << " | "
                    << std::setw(15) << "-" << "\n";
        }
    }

    std::cout << "========================================\n";

    if (!bids.empty() && !asks.empty()) {
        double spread = (asks[0].price_ - bids[0].price_) / 100.0;
        double midPrice = (bids[0].price_ + asks[0].price_) / 200.0;
        double spreadBps = (spread / midPrice) * 10000;

        std::cout << "Best Bid: $" << std::fixed << std::setprecision(2)
                << bids[0].price_ / 100.0 << "\n";
        std::cout << "Best Ask: $" << asks[0].price_ / 100.0 << "\n";
        std::cout << "Spread: $" << spread << " (" << std::setprecision(1)
                << spreadBps << " bps)\n";
        std::cout << "Mid Price: $" << std::setprecision(2) << midPrice << "\n";
    }

    std::cout << "\nResting orders: " << book.Size() << "\n";

    const auto &stats = book.GetIngestMetrics();
    std::cout << "Events handled: " << stats.messagesProcessed << "\n";
    std::cout << "Average latency: " << std::fixed << std::setprecision(3)
            << stats.GetAverageLatencyMicros() << " μs\n";

    std::cout << "========================================\n";
    std::cout << "\nPress Ctrl+C to exit...\n";
}

int main(int argc, char *argv[]) {
    curl_global_init(CURL_GLOBAL_DEFAULT);

    std::string symbol = "SOLUSDT";
    int refreshInterval = 1;
    int displayLevels = 50;

    if (argc > 1) {
        symbol = argv[1];
    }
    if (argc > 2) {
        refreshInterval = std::stoi(argv[2]);
    }
    if (argc > 3) {
        displayLevels = std::stoi(argv[3]);
    }

    std::cout << "========================================\n";
    std::cout << "  Spot depth console\n";
    std::cout << "========================================\n";
    std::cout << "Symbol: " << symbol << "\n";
    std::cout << "Refresh interval: " << refreshInterval << " seconds\n";
    std::cout << "Display levels: " << displayLevels << "\n";
    std::cout << "\nConnecting...\n\n";
    std::cout << "Usage: ./depth_console [SYMBOL] [REFRESH_SECONDS] [LEVELS]\n";
    std::cout << "Example: ./depth_console ETHUSDT 1 15\n\n";

    std::this_thread::sleep_for(std::chrono::seconds(2));

    MatchingBook book;

    try {
        while (true) {
            std::string jsonResponse = HttpGetDepthJson(symbol, displayLevels);

            if (jsonResponse.empty()) {
                std::cerr << "Failed to fetch depth snapshot\n";
                std::this_thread::sleep_for(std::chrono::seconds(refreshInterval));
                continue;
            }

            try {
                DepthRebuildMsg snapshot = ParseRestDepthJson(jsonResponse);

                if (book.IngestFeed(snapshot)) {
                    PrintDepthTable(book, symbol, displayLevels);
                } else {
                    std::cerr << "Failed to apply depth snapshot\n";
                }
            } catch (const nlohmann::json::exception &e) {
                std::cerr << "JSON parsing error: " << e.what() << "\n";
                std::cerr << "Response: " << jsonResponse.substr(0, 200) << "...\n";
            } catch (const std::exception &e) {
                std::cerr << "Error processing data: " << e.what() << "\n";
            }

            std::this_thread::sleep_for(std::chrono::seconds(refreshInterval));
        }
    } catch (const std::exception &e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        curl_global_cleanup();
        return 1;
    }

    curl_global_cleanup();

    return 0;
}
