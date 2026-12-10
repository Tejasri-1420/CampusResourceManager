// backend/tests/test_csv.cpp
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>

#include "exceptions/AppException.hpp"
#include "models/DateTime.hpp"
#include "models/Equipment.hpp"
#include "util/Csv.hpp"

using namespace crm::util;
namespace fs = std::filesystem;

namespace {
// A fresh folder for each test (named after the test, so tests running in
// parallel never share one), deleted afterwards by the destructor (RAII).
class TempFolder {
public:
    TempFolder()
        : path_(fs::temp_directory_path() /
                (std::string("crm_test_") +
                 ::testing::UnitTest::GetInstance()->current_test_info()->name())) {
        fs::remove_all(path_);
        fs::create_directories(path_);
    }
    ~TempFolder() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }
    const fs::path& path() const { return path_; }

private:
    fs::path path_;
};
}  // namespace

TEST(CsvTest, EscapesOnlyWhenNeeded) {
    EXPECT_EQ(escapeCsv("plain"), "plain");
    EXPECT_EQ(escapeCsv("a,b"), "\"a,b\"");
    EXPECT_EQ(escapeCsv("say \"hi\""), "\"say \"\"hi\"\"\"");
    EXPECT_EQ(escapeCsv(" padded "), "\" padded \"");
    EXPECT_EQ(escapeCsv("two\nlines"), "two lines");
}

TEST(CsvTest, TextThatLooksLikeAFormulaIsNeutralised) {
    EXPECT_EQ(toCsvField(std::string("=HYPERLINK(\"evil\")")), "\"'=HYPERLINK(\"\"evil\"\")\"");
    EXPECT_EQ(toCsvField("+1"), "'+1");
    EXPECT_EQ(toCsvField(-5), "-5");  // real numbers are left alone
}

TEST(CsvTest, OverloadedTemplatesPickTheRightVersion) {
    EXPECT_EQ(toCsvField(42), "42");                                  // template T
    EXPECT_EQ(toCsvField(std::string("Lab, A")), "\"Lab, A\"");       // std::string
    EXPECT_EQ(toCsvField(true), "true");                              // bool, not "1"
    EXPECT_EQ(toCsvField(std::optional<long long>{}), "");            // optional<T>, empty
    EXPECT_EQ(toCsvField(std::optional<long long>{7}), "7");          // optional<T>, value
    EXPECT_EQ(toCsvField(crm::models::DateTime(2026, 1, 2, 3, 4)), "2026-01-02 03:04");
}

TEST(CsvTest, CsvRowJoinsAnyNumberOfFields) {
    EXPECT_EQ(csvRow("only"), "only");
    EXPECT_EQ(csvRow(1, "two, too", std::optional<int>{}, false), "1,\"two, too\",,false");
}

TEST(CsvTest, ParsesQuotedFields) {
    EXPECT_EQ(parseCsvLine("a,b,c"), (std::vector<std::string>{"a", "b", "c"}));
    EXPECT_EQ(parseCsvLine("\"a,b\",\"say \"\"hi\"\"\",,end\r"),
              (std::vector<std::string>{"a,b", "say \"hi\"", "", "end"}));
    EXPECT_EQ(parseCsvLine(""), (std::vector<std::string>{""}));
    EXPECT_THROW(parseCsvLine("\"never closed,x"), crm::exceptions::ValidationException);
}

TEST(CsvFileTest, WriteThenReadAFile) {
    TempFolder folder;
    const fs::path file = folder.path() / "reports" / "usage.csv";  // folder created automatically
    writeCsvFile(file, "lab,hours", {csvRow("CSL-101", 12), csvRow("Lab, Annex", 3)});

    ASSERT_TRUE(fs::exists(file));
    const auto rows = readCsvFile(file);
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[1][0], "Lab, Annex");
    EXPECT_EQ(rows[1][1], "3");
    EXPECT_EQ(readCsvFile(file, false).size(), 3u);  // header included
}

TEST(CsvFileTest, MissingFileThrows) {
    TempFolder folder;
    EXPECT_THROW(readCsvFile(folder.path() / "nope.csv"), std::runtime_error);
}

TEST(CsvFileTest, EquipmentExportAndImportThroughFileStreams) {
    using crm::models::Equipment;
    TempFolder folder;
    const fs::path file = folder.path() / "equipment.csv";
    {
        std::ofstream out(file);  // std::ofstream IS-A std::ostream
        Equipment::writeCsv(out, {Equipment(0, "OSC-1", "Oscilloscope", "Electronics", 1, 4),
                                  Equipment(0, "PC-1", "Desktop", "Computers", std::nullopt, 25)});
    }  // file is flushed and closed here (RAII)

    std::ifstream in(file);  // std::ifstream IS-A std::istream
    const auto imported = Equipment::readCsv(in);
    EXPECT_TRUE(imported.errors.empty());
    ASSERT_EQ(imported.items.size(), 2u);
    EXPECT_EQ(imported.items[0].quantityTotal(), 4);
    EXPECT_FALSE(imported.items[1].labId().has_value());
}
