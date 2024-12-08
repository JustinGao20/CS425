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

void writeFilteredResultsToFile(const std::string &line) {
    std::ofstream outFile("filtered_output_app1.log");
    if (line.empty()) {
        // If the line is empty, do nothing and just return
        return;
    }
    if (!outFile.is_open()) {
        std::cerr << "Error: cannot open file filtered_output_app1.txt for writing.\n";
    }

    // Write the single line to the output file
    outFile << line << "\n";

    outFile.close();
}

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
