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

std::vector<std::string> filterLinesContainingPattern(
    const std::string &filename,
    const std::string &pattern
) {
    std::vector<std::string> result;

    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: cannot open file " << filename << "\n";
        return result;
    }

    std::string line;

    // Read the rest of the file line by line
    while (std::getline(file, line)) {
        if (line.find(pattern) != std::string::npos) {
            // The entire line contains the pattern, store the full line
            result.push_back(line);
        }
    }

    return result;
}

// New function: writes filtered results to a file
void writeFilteredResultsToFile( 
    const std::string &filename,
    const std::string &pattern
) {
    // Get the filtered lines
    const std::vector<std::string> &filteredLines = filterLinesContainingPattern(filename, pattern);

    std::ofstream outFile("filtered_output_app1.txt");
    if (!outFile.is_open()) {
        std::cerr << "Error: cannot open file " << "filtered_output_app1.txt" << " for writing.\n";
        return; // Return empty vector if no file could be opened
    }

    for (const auto &line : filteredLines) {
        // Write full line to the output file
        outFile << line << "\n";
    }

    outFile.close();
}

// Extracts (OBJECTID, Sign_Type) pairs from a vector of CSV lines
std::vector<std::pair<std::string, std::string>> extractObjectIDAndSignTypeFromFile() {
    std::vector<std::pair<std::string, std::string>> objectIDSignTypePairs;

    std::ifstream inFile("filtered_output_app1.txt");
    if (!inFile.is_open()) {
        std::cerr << "Error: cannot open file filtered_output_app1.txt for reading.\n";
        return objectIDSignTypePairs; // returns empty vector
    }

    std::string line;
    while (std::getline(inFile, line)) {
        // Parse the line to extract OBJECTID and Sign_Type
        auto fields = splitCSVLine(line);

        // Ensure we have enough fields for OBJECTID and Sign_Type
        if (fields.size() <= Sign_Type) {
            fields.resize(Sign_Type + 1, "");
        }

        std::string objectID = (OBJECTID < fields.size()) ? fields[OBJECTID] : "";
        std::string signType = (Sign_Type < fields.size()) ? fields[Sign_Type] : "";

        objectIDSignTypePairs.emplace_back(objectID, signType);
    }

    inFile.close();
    return objectIDSignTypePairs;
}


// This function reads from the previously saved filtered file and counts categories
// based on Sign_Post type.
std::unordered_map<std::string, int> countCategoriesForSignPostType(
    const std::string &signPostType
) {
    std::unordered_map<std::string, int> categoryCounts;

    std::ifstream file("filtered_output.txt");
    if (!file.is_open()) {
        std::cerr << "Error: cannot open filtered file " << "filtered_output.txt" << "\n";
        return categoryCounts;
    }

    std::string line;

    // Need at least up to Category = 8
    while (std::getline(file, line)) {
        auto fields = splitCSVLine(line);
        const std::string &signPost = fields[Sign_Post];
        const std::string &category = fields[Category];

        if (signPost == signPostType) {
            categoryCounts[category]++;
        }
    }

    return categoryCounts;
}



// int main(int argc, char* argv[]) {
//     // Example usage:
//     // Suppose you have a partition file named "partition1.txt"
//     // and you want to:
//     // 1) Filter lines containing the pattern "Mast Arm"
//     // 2) Count categories for signs having "Punched Telespar" as Sign_Post
//     // 3) Also run the combined process in one go

//     std::string filename = "../dataset/Traffic_Signs.txt";
//     std::string pattern = "Punched Telespar";            // pattern to search for in the lines
//     std::string signPostType = "Punched Telespar"; // Sign_Post type to filter categories

//     // 1) Use the filterLinesContainingPattern function
//     auto filteredResults = writeFilteredResultsToFile(filename, pattern);
//     std::cout << "Filtered Results (OBJECTID, Sign_Type) containing pattern \"" 
//               << pattern << "\":\n";
//     for (const auto &res : filteredResults) {
//         std::cout << "OBJECTID: " << res.first << ", Sign_Type: " << res.second << "\n";
//     }

//     // 2) Use the countCategoriesForSignPostType function
//     auto categoryCounts = countCategoriesForSignPostType(signPostType);
//     std::cout << "\nCategory counts for Sign_Post = \"" << signPostType << "\":\n";
//     for (const auto &kv : categoryCounts) {
//         std::cout << "Category: \"" << kv.first << "\" -> " << kv.second << "\n";
//     }

//     return 0;
// }