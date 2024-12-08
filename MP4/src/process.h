#ifndef PROCESS_H
#define PROCESS_H

#include <string>
#include <vector>
#include <utility>
#include <unordered_map>

static const size_t X                = 0;
static const size_t Y                = 1;
static const size_t OBJECTID         = 2;
static const size_t Sign_Type        = 3;
static const size_t Size_            = 4;
static const size_t Supplement       = 5;
static const size_t Sign_Post        = 6;
static const size_t Year_Insta       = 7;
static const size_t Category         = 8;
static const size_t Notes            = 9;
static const size_t MUTCD            = 10;
static const size_t Ownership        = 11;
static const size_t FACILITYID       = 12;
static const size_t Schools          = 13;
static const size_t Location_Adjusted = 14;
static const size_t Replacement_Zone = 15;
static const size_t Sign_Text        = 16;
static const size_t Set_ID           = 17;
static const size_t FieldVerifiedDate = 18;
static const size_t GlobalID         = 19;

// struct PartitionEntry {
//     std::string X_val;
//     std::string Y_val;
//     std::string OBJECTID_val;
//     std::string Sign_Type_val;
//     std::string Size__val;
//     std::string Supplement_val;
//     std::string Sign_Post_val;
//     std::string Year_Insta_val;
//     std::string Category_val;
//     std::string Notes_val;
//     std::string MUTCD_val;
//     std::string Ownership_val;
//     std::string FACILITYID_val;
//     std::string Schools_val;
//     std::string Location_Adjusted_val;
//     std::string Replacement_Zone_val;
//     std::string Sign_Text_val;
//     std::string Set_ID_val;
//     std::string FieldVerifiedDate_val;
//     std::string GlobalID_val;
// };

// inline PartitionEntry parsePartitionEntry(const std::vector<std::string> &fields) {
//     PartitionEntry entry;
//     entry.X_val                = fields[X];
//     entry.Y_val                = fields[Y];
//     entry.OBJECTID_val         = fields[OBJECTID];
//     entry.Sign_Type_val        = fields[Sign_Type];
//     entry.Size__val            = fields[Size_];
//     entry.Supplement_val       = fields[Supplement];
//     entry.Sign_Post_val        = fields[Sign_Post];
//     entry.Year_Insta_val       = fields[Year_Insta];
//     entry.Category_val         = fields[Category];
//     entry.Notes_val            = fields[Notes];
//     entry.MUTCD_val            = fields[MUTCD];
//     entry.Ownership_val        = fields[Ownership];
//     entry.FACILITYID_val       = fields[FACILITYID];
//     entry.Schools_val          = fields[Schools];
//     entry.Location_Adjusted_val= fields[Location_Adjusted];
//     entry.Replacement_Zone_val = fields[Replacement_Zone];
//     entry.Sign_Text_val        = fields[Sign_Text];
//     entry.Set_ID_val           = fields[Set_ID];
//     entry.FieldVerifiedDate_val= fields[FieldVerifiedDate];
//     entry.GlobalID_val         = fields[GlobalID];
//     return entry;
// }


// For Application One, it needs to operations. op1: filters a line based on the pattern, op2: selects the two columns 
// Filters the given CSV file for lines containing 'pattern'.
// Returns a vector of (OBJECTID, Sign_Type) pairs.
// op1
std::string filterLinesContainingPattern(
    const std::string &line,
    const std::string &pattern
);

// void writeFilteredResultsToFile(const std::string &line);

// op2
std::pair<std::string, std::string> extractObjectIDAndSignTypeFromLine(const std::string &line);


//For Application Two, it needs to operations. op1: filters the Traffic Signs, op2: Do the counts
// Counts the occurrences of each category among signs that have Sign_Post == signPostType.
//op1
std::string filterTrafficSignBySignPostType(const std::string &line,const std::string &signPostType);

// Returns a map of Category -> Count.
//op2
std::string getCategoryFromLine(const std::string &line);


#endif // PROCESS_H