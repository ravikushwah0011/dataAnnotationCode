#include <iostream>
#include <string>
#include <vector>
#include <regex>
#include <algorithm>
#include <curl/curl.h>


struct DataPoint {
    int x;
    std::string ch;
    int y;
};


size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size * nmemb);
    return size * nmemb;
}


std::string fetchURL(const std::string& url) {
    CURL* curl;
    CURLcode res;
    std::string readBuffer;

    curl = curl_easy_init();
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);
        
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        
        res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);
        
        if (res != CURLE_OK) {
            std::cerr << "curl_easy_perform() failed: " << curl_easy_strerror(res) << std::endl;
        }
    }
    return readBuffer;
}


std::string cleanCellText(std::string html, bool is_char) {
    
    std::regex tagRegex("<[^>]*>");
    html = std::regex_replace(html, tagRegex, "");
    
    
    size_t pos;
    while ((pos = html.find("&nbsp;")) != std::string::npos) {
        html.replace(pos, 6, " ");
    }
    
    
    html.erase(std::remove(html.begin(), html.end(), '\r'), html.end());
    html.erase(std::remove(html.begin(), html.end(), '\n'), html.end());
    
    if (!is_char) {
        
        html.erase(0, html.find_first_not_of(" \t"));
        size_t last = html.find_last_not_of(" \t");
        if (last != std::string::npos) {
            html.erase(last + 1);
        } else {
            html.clear();
        }
    }
    
    return html;
}


void print_unicode_grid_from_google_doc(const std::string& url) {
    
    std::string html = fetchURL(url);
    if (html.empty()) {
        std::cerr << "Error: Could not retrieve data from URL." << std::endl;
        return;
    }

    
    std::regex rowRegex("<tr[^>]*>([\\s\\S]*?)<\\/tr>");
    std::regex cellRegex("<td[^>]*>([\\s\\S]*?)<\\/td>");

    auto rows_begin = std::sregex_iterator(html.begin(), html.end(), rowRegex);
    auto rows_end = std::sregex_iterator();

    std::vector<DataPoint> points;
    int max_x = 0;
    int max_y = 0;

    bool isHeader = true;
    int x_idx = -1, char_idx = -1, y_idx = -1;

    for (std::sregex_iterator i = rows_begin; i != rows_end; ++i) {
        std::smatch row_match = *i;
        std::string row_content = row_match[1].str();
        
        std::vector<std::string> raw_cells;
        auto cells_begin = std::sregex_iterator(row_content.begin(), row_content.end(), cellRegex);
        auto cells_end = std::sregex_iterator();
        
        for (std::sregex_iterator j = cells_begin; j != cells_end; ++j) {
            std::smatch cell_match = *j;
            raw_cells.push_back(cell_match[1].str());
        }
        
        if (raw_cells.empty()) continue;
        
        
        if (isHeader) {
            for (size_t c = 0; c < raw_cells.size(); ++c) {
                std::string header = cleanCellText(raw_cells[c], false);
                if (header.find("x-coordinate") != std::string::npos) x_idx = c;
                else if (header.find("Character") != std::string::npos) char_idx = c;
                else if (header.find("y-coordinate") != std::string::npos) y_idx = c;
            }
            
            if (x_idx == -1 || char_idx == -1 || y_idx == -1) {
                x_idx = 0; char_idx = 1; y_idx = 2;
            }
            isHeader = false;
            continue;
        }
        
        
        if (raw_cells.size() > (size_t)std::max({x_idx, char_idx, y_idx})) {
            try {
                std::string x_str = cleanCellText(raw_cells[x_idx], false);
                std::string ch_str = cleanCellText(raw_cells[char_idx], true);
                std::string y_str = cleanCellText(raw_cells[y_idx], false);
                
                if (x_str.empty() || y_str.empty()) continue;
                
                int x = std::stoi(x_str);
                int y = std::stoi(y_str);
                
                if (ch_str.empty()) ch_str = " "; 
                
                points.push_back({x, ch_str, y});
                if (x > max_x) max_x = x;
                if (y > max_y) max_y = y;
            } catch (...) {
                
            }
        }
    }

    if (points.empty()) {
        std::cout << "No valid grid data found in the document." << std::endl;
        return;
    }

     std::vector<std::vector<std::string>> grid(max_y + 1, std::vector<std::string>(max_x + 1, " "));

    for (const auto& pt : points) {
        if (pt.x >= 0 && pt.x <= max_x && pt.y >= 0 && pt.y <= max_y) {
            grid[pt.y][pt.x] = pt.ch;
        }
    }

    for (int y = max_y; y >= 0; --y) {
        for (int x = 0; x <= max_x; ++x) {
            std::cout << grid[y][x];
        }
        std::cout << "\n";
    }
}

int main() {
    
    curl_global_init(CURL_GLOBAL_ALL);

    std::string target_url = "https://docs.google.com/document/d/e/2PACX-1vSvM5gDlNvt7npYHhp_XfsJvuntUhq184By5xO_pA4b_gCWeXb6dM6ZxwN8rE6S4ghUsCj2VKR21oEP/pub";
    
    std::cout << "Fetching and printing secret message...\n" << std::endl;
    print_unicode_grid_from_google_doc(target_url);

    curl_global_cleanup();
    return 0;
}