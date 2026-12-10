// backend/tests/test_equipment.cpp
#include <gtest/gtest.h>

#include <algorithm>
#include <sstream>
#include <vector>

#include "exceptions/AppException.hpp"
#include "models/Equipment.hpp"

using namespace crm::models;
using crm::exceptions::InvalidStateTransitionException;
using crm::exceptions::ValidationException;

namespace {
Equipment scope(int quantity = 3, EquipmentStatus status = EquipmentStatus::Available) {
    return Equipment(1, "osc-001", "Digital Oscilloscope", "Electronics", 2, quantity, status);
}
}  // namespace

TEST(EquipmentTest, ValidatesAndNormalisesFields) {
    const Equipment item = scope();
    EXPECT_EQ(item.assetTag(), "OSC-001");  // upper-cased
    EXPECT_EQ(item.labId(), 2);

    EXPECT_THROW(Equipment(0, "", "Name", "Cat", 1, 1), ValidationException);
    EXPECT_THROW(Equipment(0, "BAD TAG", "Name", "Cat", 1, 1), ValidationException);
    EXPECT_THROW(Equipment(0, "OK-1", " ", "Cat", 1, 1), ValidationException);
    EXPECT_THROW(Equipment(0, "OK-1", "Name", "", 1, 1), ValidationException);
    EXPECT_THROW(Equipment(0, "OK-1", "Name", "Cat", 1, -1), ValidationException);
    EXPECT_THROW(Equipment(0, "OK-1", "Name", "Cat", 0, 1), ValidationException);  // lab id 0
    EXPECT_NO_THROW(Equipment(0, "OK-1", "Name", "Cat", std::nullopt, 0));       // unassigned
}

TEST(EquipmentTest, BookedStatusCannotBeStored) {
    EXPECT_THROW(scope(3, EquipmentStatus::Booked), ValidationException);
}

TEST(EquipmentTest, NotOperatorMeansNotBookable) {
    EXPECT_FALSE(!scope());                                      // available, has units
    EXPECT_TRUE(!scope(3, EquipmentStatus::Damaged));            // damaged
    EXPECT_TRUE(!scope(3, EquipmentStatus::UnderMaintenance));   // in repair
    EXPECT_TRUE(!scope(0));                                      // no units at all
}

TEST(EquipmentTest, EffectiveStatusAndAvailableUnits) {
    const Equipment item = scope(3);
    EXPECT_EQ(item.effectiveStatus(0), EquipmentStatus::Available);
    EXPECT_EQ(item.effectiveStatus(2), EquipmentStatus::Available);
    EXPECT_EQ(item.effectiveStatus(3), EquipmentStatus::Booked);
    EXPECT_EQ(item.availableUnits(2), 1);
    EXPECT_EQ(item.availableUnits(5), 0);
    EXPECT_EQ(scope(3, EquipmentStatus::Damaged).availableUnits(0), 0);
    EXPECT_EQ(scope(3, EquipmentStatus::Damaged).effectiveStatus(3), EquipmentStatus::Damaged);
}

TEST(EquipmentTest, StatusTransitionsFollowTheStateMachine) {
    Equipment item = scope();
    item.changeStatus(EquipmentStatus::Damaged);
    item.changeStatus(EquipmentStatus::UnderMaintenance);
    item.changeStatus(EquipmentStatus::Available);  // repaired
    EXPECT_EQ(item.status(), EquipmentStatus::Available);

    Equipment damaged = scope(3, EquipmentStatus::Damaged);
    EXPECT_THROW(damaged.changeStatus(EquipmentStatus::Available), InvalidStateTransitionException);

    Equipment retired = scope(3, EquipmentStatus::Retired);
    for (auto next : {EquipmentStatus::Available, EquipmentStatus::Damaged,
                      EquipmentStatus::UnderMaintenance, EquipmentStatus::Booked}) {
        EXPECT_FALSE(retired.canTransitionTo(next));
    }
    try {
        retired.changeStatus(EquipmentStatus::Available);
        FAIL();
    } catch (const InvalidStateTransitionException& error) {
        EXPECT_EQ(error.httpStatus(), 409);
    }
    EXPECT_FALSE(scope().canTransitionTo(EquipmentStatus::Available));  // no-op change
}

TEST(EquipmentTest, StockOperatorsChainAndValidate) {
    Equipment item = scope(3);
    (item += 2) -= 1;  // both return Equipment&, so they chain
    EXPECT_EQ(item.quantityTotal(), 4);
    EXPECT_THROW(item -= 5, ValidationException);
    EXPECT_THROW(item += 0, ValidationException);
    EXPECT_THROW(item -= -1, ValidationException);
    EXPECT_EQ(item.quantityTotal(), 4);  // unchanged after the failures
}

TEST(EquipmentTest, EqualityIsByAssetTagAndSortingIsByName) {
    const Equipment a(1, "A-1", "Projector", "AV", 1, 2);
    const Equipment sameTag(2, "a-1", "Different name", "AV", 1, 9);
    const Equipment b(3, "B-1", "Arduino Kit", "Electronics", 1, 10);
    EXPECT_TRUE(a == sameTag);
    EXPECT_TRUE(a != b);

    std::vector<Equipment> items{a, b};
    std::sort(items.begin(), items.end());  // uses the global operator<
    EXPECT_EQ(items.front().name(), "Arduino Kit");
}

TEST(EquipmentTest, SettersValidateAndChain) {
    Equipment item = scope();
    item.setName("Oscilloscope 100MHz").setCategory("Test Equipment").assignToLab(std::nullopt);
    EXPECT_EQ(item.name(), "Oscilloscope 100MHz");
    EXPECT_FALSE(item.labId().has_value());
    EXPECT_THROW(item.setName(""), ValidationException);
}

TEST(EquipmentCsvTest, StreamOperatorsRoundTripOneRow) {
    const Equipment original(0, "PRJ-7", "Projector, Epson \"X\"", "AV", 4, 2,
                             EquipmentStatus::UnderMaintenance, "lamp dim");
    std::stringstream buffer;
    buffer << original << '\n';
    EXPECT_EQ(buffer.str(),
              "PRJ-7,\"Projector, Epson \"\"X\"\"\",AV,4,2,UNDER_MAINTENANCE,lamp dim\n");

    Equipment parsed;
    buffer >> parsed;
    ASSERT_FALSE(buffer.fail());
    EXPECT_EQ(parsed.name(), original.name());
    EXPECT_EQ(parsed.status(), EquipmentStatus::UnderMaintenance);
    EXPECT_EQ(parsed.labId(), 4);
}

TEST(EquipmentCsvTest, ExtractionFailureSetsFailbitAndKeepsTarget) {
    std::istringstream in("ONLY,three,columns\n");
    Equipment target = scope();
    in >> target;
    EXPECT_TRUE(in.fail());
    EXPECT_EQ(target.assetTag(), "OSC-001");
}

TEST(EquipmentCsvTest, ReadCsvKeepsGoodRowsAndReportsBadOnes) {
    std::istringstream in(
        "asset_tag,name,category,lab_id,quantity,status,condition_note\n"
        "OSC-1,Oscilloscope,Electronics,1,3,AVAILABLE,\n"
        "BAD,Thing,Cat,1,lots,AVAILABLE,\n"
        "\n"
        "PC-9,Desktop PC,Computers,,20,available,new batch\r\n"
        "X-1,Widget,Cat,1,1,BOOKED,\n");
    const EquipmentCsvImport result = Equipment::readCsv(in);
    ASSERT_EQ(result.items.size(), 2u);
    EXPECT_EQ(result.items[1].assetTag(), "PC-9");
    EXPECT_FALSE(result.items[1].labId().has_value());
    ASSERT_EQ(result.errors.size(), 2u);
    EXPECT_NE(result.errors[0].find("line 3"), std::string::npos);
    EXPECT_NE(result.errors[0].find("quantity"), std::string::npos);
    EXPECT_NE(result.errors[1].find("line 6"), std::string::npos);
}

TEST(EquipmentCsvTest, WriteCsvThenReadCsvGivesTheSameItems) {
    const std::vector<Equipment> items{scope(), Equipment(0, "PC-1", "PC", "Computers", 1, 30)};
    std::stringstream buffer;
    Equipment::writeCsv(buffer, items);
    const auto result = Equipment::readCsv(buffer);
    ASSERT_TRUE(result.errors.empty());
    ASSERT_EQ(result.items.size(), 2u);
    EXPECT_TRUE(result.items[0] == items[0]);
    EXPECT_EQ(result.items[1].quantityTotal(), 30);
}
