#include "process.h"
#include <iostream>
#include <fstream>
#include <tuple>

static std::vector<std::string> splitCSVLine(const std::string &line) {
    std::vector<std::string> fields;
    bool inQuotes = false;
    std::string field;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            inQuotes = !inQuotes;
            field.push_back(c);
        } else if (c == ',' && !inQuotes) {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(c);
        }
    }
    fields.push_back(field);
    return fields;
}

std::string filterLinesContainingPattern(
    const std::string &line,
    const std::string &pattern
) {
    // Read the rest of the file line by line
    if (line.find(pattern) != std::string::npos) {
        return line;
    } else {
        return "";
    }
}

// void writeFilteredResultsToFile(const std::string &line) {
//     std::ofstream outFile("filtered_output_app1.log");
//     if (line.empty()) {
//         // If the line is empty, do nothing and just return
//         return;
//     }
//     if (!outFile.is_open()) {
//         std::cerr << "Error: cannot open file filtered_output_app1.txt for writing.\n";
//     }

//     // Write the single line to the output file
//     outFile << line << "\n";

//     outFile.close();
// }

// Extracts (OBJECTID, Sign_Type) pairs from a vector of CSV lines
std::pair<std::string, std::string> extractObjectIDAndSignTypeFromLine(const std::string &line) {
    auto fields = splitCSVLine(line);
    // Ensure we have enough fields for OBJECTID and Sign_Type
    if (fields.size() <= Sign_Type) {
        fields.resize(Sign_Type + 1, "");
    }
    std::string objectID = (OBJECTID < fields.size()) ? fields[OBJECTID] : "";
    std::string signType = (Sign_Type < fields.size()) ? fields[Sign_Type] : "";
    return {objectID, signType};
}


std::string filterTrafficSignBySignPostType(const std::string &line,const std::string &signPostType) {
    // Parse the line
    auto fields = splitCSVLine(line);

    // Ensure we have enough fields at least up to Sign_Post
    if (fields.size() <= Sign_Post) {
        fields.resize(Sign_Post + 1, "");
    }

    const std::string &signPostVal = fields[Sign_Post];

    // Exact match with signPostType
    if (signPostVal == signPostType) 
    {
        return line;
    }
    else 
    {
        return "";
    }
}

std::string getCategoryFromLine(const std::string &line) {
    auto fields = splitCSVLine(line);

    // Ensure we have enough fields for Category
    if (fields.size() <= Category) {
        fields.resize(Category + 1, "");
    }

    const std::string &category = fields[Category];
    return category;
}

// Reads from filtered_output.txt and counts categories.
// Treat missing data as empty string, and a single space ' ' as distinct key.
// std::unordered_map<std::string, int> countCategoriesFromFile() {
//     std::unordered_map<std::string, int> categoryCounts;
//     std::ifstream file("filtered_output.txt");
//     if (!file.is_open()) {
//         std::cerr << "Error: cannot open filtered_output.txt for reading.\n";
//         return categoryCounts;
//     }

//     std::string line;
//     while (std::getline(file, line)) {
//         auto fields = splitCSVLine(line);

//         // Ensure we have enough fields for Category
//         if (fields.size() <= Category) {
//             fields.resize(Category + 1, "");
//         }

//         const std::string &category = fields[Category];

//         // Since we do not trim fields, "" remains "" and " " remains " ".
//         // No special handling is needed for them to remain distinct keys.

//         categoryCounts[category]++;
//     }

//     file.close();
//     return categoryCounts;
// }


// int main() {
//     std::string filename = "../dataset/Traffic_Signs.txt";
//     std::string pattern = "Champaign"; // pattern to search for in the lines
//     // Ensure x1_param is set to something valid, for example:
//     std::string x1_param = "Punched Telespar";  // or another signPostType that you want to filter by

//     std::ifstream file(filename);
//     if (!file.is_open()) {
//         std::cerr << "Error: cannot open file " << filename << "\n";
//         return 1;
//     }

//     std::string line;
//     int count = 0;
//     std::unordered_map<std::string, int> categoryCounts;
    
//     // while (std::getline(file, line)) {
//     //     auto filteredResults = filterLinesContainingPattern(line, pattern);
//     //     if (!filteredResults.empty()) {
//     //     // If the line is empty, do nothing and just return
//     //         count++;
//     //     } else {
//     //         count = count;
//     //     }
//     // }


//     // Process each line, filter by signPostType and get the category
//     while (std::getline(file, line)) {
//         auto matchedResults = filterTrafficSignBySignPostType(line, x1_param);
//         if (!matchedResults.empty()) {
//             count++;
//             // Extract category from the matched line
//             auto category = getCategoryFromLine(matchedResults);
//             categoryCounts[category]++;
//         }
//     }

//     file.close();

//     // Print the total number of matched lines
//     std::cout << "Number of matched lines: " << count << std::endl;

//     // Print all category results
//     std::cout << "Category Results:\n";
//     for (const auto &kv : categoryCounts) {
//         std::cout << "Category: \"" << kv.first << "\" -> " << kv.second << "\n";
//     }

//     return 0;
// }