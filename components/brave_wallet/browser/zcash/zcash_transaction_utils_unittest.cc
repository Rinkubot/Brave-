/* Copyright (c) 2024 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/components/brave_wallet/browser/zcash/zcash_transaction_utils.h"

#include <utility>

#include "brave/components/brave_wallet/browser/zcash/zcash_test_utils.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace brave_wallet {

TEST(ZCashTransactionUtilsUnitTest, PickZCashTransparentInputs) {
  // Max amount, but fee is greater
  {
    ZCashWalletService::UtxoMap utxo_map;
    utxo_map["1"] = GetZCashUtxo(1);
    utxo_map["2"] = GetZCashUtxo(2);
    utxo_map["3"] = GetZCashUtxo(3);
    auto result = PickZCashTransparentInputs(utxo_map, kZCashFullAmount, 2);
    EXPECT_FALSE(result);
  }

  // Max amount
  {
    ZCashWalletService::UtxoMap utxo_map;
    utxo_map["10000"] = GetZCashUtxo(10000);
    utxo_map["20000"] = GetZCashUtxo(20000);
    utxo_map["30000"] = GetZCashUtxo(30000);
    auto result = PickZCashTransparentInputs(utxo_map, kZCashFullAmount, 2);
    EXPECT_EQ(result->change, 0u);
    EXPECT_EQ(result->fee, CalculateZCashTxFee(3, 2).ValueOrDie());
    EXPECT_EQ(result->inputs[0].utxo_address, "10000");
    EXPECT_EQ(result->inputs[0].utxo_value, 10000u);

    EXPECT_EQ(result->inputs[1].utxo_address, "20000");
    EXPECT_EQ(result->inputs[1].utxo_value, 20000u);

    EXPECT_EQ(result->inputs[2].utxo_address, "30000");
    EXPECT_EQ(result->inputs[2].utxo_value, 30000u);
  }

  // Not enough funds
  {
    ZCashWalletService::UtxoMap utxo_map;
    utxo_map["1"] = GetZCashUtxo(1);
    utxo_map["2"] = GetZCashUtxo(2);
    utxo_map["3"] = GetZCashUtxo(3);
    auto result = PickZCashTransparentInputs(utxo_map, 10, 2);
    EXPECT_FALSE(result);
  }

  // With change
  {
    ZCashWalletService::UtxoMap utxo_map;
    utxo_map["10000"] = GetZCashUtxo(10000);
    utxo_map["20000"] = GetZCashUtxo(20000);
    utxo_map["30000"] = GetZCashUtxo(30000);
    utxo_map["40000"] = GetZCashUtxo(40000);

    auto result = PickZCashTransparentInputs(utxo_map, 30000, 0);
    EXPECT_TRUE(result);
    EXPECT_EQ(result->change, 15000u);
    EXPECT_EQ(result->fee, CalculateZCashTxFee(3, 0).ValueOrDie());
    EXPECT_EQ(result->inputs[0].utxo_address, "10000");
    EXPECT_EQ(result->inputs[0].utxo_value, 10000u);

    EXPECT_EQ(result->inputs[1].utxo_address, "20000");
    EXPECT_EQ(result->inputs[1].utxo_value, 20000u);

    EXPECT_EQ(result->inputs[2].utxo_address, "30000");
    EXPECT_EQ(result->inputs[2].utxo_value, 30000u);
  }
}

#if BUILDFLAG(ENABLE_ORCHARD)
TEST(ZCashTransactionUtilsUnitTest, PickZCashOrchardInputs) {
  // Able to select inputs
  {
    std::vector<OrchardNote> notes;
    notes.push_back(OrchardNote{{}, 1u, {}, 100000u, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 2u, {}, 200000u, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 3u, {}, 70000u, 0, {}, {}});
    auto result = PickZCashOrchardInputs(notes, 150000u);
    EXPECT_TRUE(result.has_value());
    EXPECT_EQ(result->change, 170000u - 150000u - result->fee);  // 17 - 15
    EXPECT_EQ(result->inputs.size(), 2u);
    EXPECT_EQ(result->fee, 15000u);
    EXPECT_EQ(result->inputs.size(), 2u);
    EXPECT_EQ(result->inputs[0].amount, 70000u);
    EXPECT_EQ(result->inputs[0].block_id, 3u);
    EXPECT_EQ(result->inputs[1].amount, 100000u);
    EXPECT_EQ(result->inputs[1].block_id, 1u);
  }

  // Full amount
  {
    std::vector<OrchardNote> notes;
    notes.push_back(OrchardNote{{}, 1u, {}, 100000u, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 2u, {}, 200000u, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 3u, {}, 70000u, 0, {}, {}});
    auto result = PickZCashOrchardInputs(notes, kZCashFullAmount);
    EXPECT_TRUE(result.has_value());
    EXPECT_EQ(result->change, 0u);  // 17 - 15
    EXPECT_EQ(result->inputs.size(), 3u);
    EXPECT_EQ(result->fee, 20000u);
    EXPECT_EQ(result->inputs[0].amount, 100000u);
    EXPECT_EQ(result->inputs[0].block_id, 1u);
    EXPECT_EQ(result->inputs[1].amount, 200000u);
    EXPECT_EQ(result->inputs[1].block_id, 2u);
    EXPECT_EQ(result->inputs[2].amount, 70000u);
    EXPECT_EQ(result->inputs[2].block_id, 3u);
  }

  // Unable to pick inputs
  {
    std::vector<OrchardNote> notes;
    notes.push_back(OrchardNote{{}, 1u, {}, 100000u, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 2u, {}, 200000u, 0, {}, {}});
    auto result = PickZCashOrchardInputs(notes, 300000u);
    EXPECT_FALSE(result.has_value());
  }

  // Empty inputs
  {
    auto result =
        PickZCashOrchardInputs(std::vector<OrchardNote>(), kZCashFullAmount);
    EXPECT_FALSE(result.has_value());
  }

  // Empty inputs
  {
    auto result = PickZCashOrchardInputs(std::vector<OrchardNote>(), 10000u);
    EXPECT_FALSE(result.has_value());
  }

  // Inputs overflow
  {
    std::vector<OrchardNote> notes;
    notes.push_back(OrchardNote{{}, 1u, {}, 0xFFFFFFFFFFFFFFFF, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 2u, {}, 0xFFFFFFFFFFFFFFFF, 0, {}, {}});
    auto result = PickZCashOrchardInputs(notes, kZCashFullAmount);
    EXPECT_FALSE(result.has_value());
  }

  // Inputs overflow
  {
    std::vector<OrchardNote> notes;
    notes.push_back(OrchardNote{{}, 1u, {}, 0xAAAAAAAAAAAAAAAA, 0, {}, {}});
    notes.push_back(OrchardNote{{}, 2u, {}, 0x8888888888888888, 0, {}, {}});
    auto result = PickZCashOrchardInputs(notes, kZCashFullAmount);
    EXPECT_FALSE(result.has_value());
  }
}
#endif  // BUILDFLAG(ENABLE_ORCHARD)

TEST(ZCashTransactionUtilsUnitTest, ValidateTransaction) {
  // Valid transparent-only transaction
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    // Add transparent inputs
    auto& input1 = tx.transparent_part().inputs.emplace_back();
    input1.utxo_value = 10000u;
    auto& input2 = tx.transparent_part().inputs.emplace_back();
    input2.utxo_value = 20000u;

    // Add transparent outputs
    auto& output1 = tx.transparent_part().outputs.emplace_back();
    output1.amount = 15000u;
    auto& output2 = tx.transparent_part().outputs.emplace_back();
    output2.amount = 10000u;

    // 30000 (inputs) = 25000 (outputs) + 5000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Valid transparent-only transaction with single input/output
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    auto& input = tx.transparent_part().inputs.emplace_back();
    input.utxo_value = 10000u;

    auto& output = tx.transparent_part().outputs.emplace_back();
    output.amount = 5000u;

    // 10000 (input) = 5000 (output) + 5000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Invalid transparent transaction - inputs < outputs + fee
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    auto& input = tx.transparent_part().inputs.emplace_back();
    input.utxo_value = 10000u;

    auto& output = tx.transparent_part().outputs.emplace_back();
    output.amount = 6000u;

    // 10000 (input) < 6000 (output) + 5000 (fee) = 11000
    EXPECT_FALSE(ValidateTransaction(tx));
  }

  // Invalid transparent transaction - inputs > outputs + fee
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    auto& input = tx.transparent_part().inputs.emplace_back();
    input.utxo_value = 20000u;

    auto& output = tx.transparent_part().outputs.emplace_back();
    output.amount = 10000u;

    // 20000 (input) > 10000 (output) + 5000 (fee) = 15000
    EXPECT_FALSE(ValidateTransaction(tx));
  }

  // Valid transaction with zero fee
  {
    ZCashTransaction tx;
    tx.set_fee(0u);

    auto& input = tx.transparent_part().inputs.emplace_back();
    input.utxo_value = 10000u;

    auto& output = tx.transparent_part().outputs.emplace_back();
    output.amount = 10000u;

    // 10000 (input) = 10000 (output) + 0 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Valid transaction with empty inputs and outputs (zero fee)
  {
    ZCashTransaction tx;
    tx.set_fee(0u);

    // 0 (inputs) = 0 (outputs) + 0 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Test with multiple transparent inputs and outputs
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    // Multiple inputs
    for (uint64_t value : {5000u, 10000u, 15000u, 20000u}) {
      auto& input = tx.transparent_part().inputs.emplace_back();
      input.utxo_value = value;
    }

    // Multiple outputs
    for (uint64_t amount : {10000u, 15000u, 20000u}) {
      auto& output = tx.transparent_part().outputs.emplace_back();
      output.amount = amount;
    }

    // 50000 (inputs) = 45000 (outputs) + 5000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

#if BUILDFLAG(ENABLE_ORCHARD)
  // Valid orchard-only transaction
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    // Add orchard inputs
    auto& input1 = tx.orchard_part().inputs.emplace_back();
    input1.note.amount = 10000u;
    auto& input2 = tx.orchard_part().inputs.emplace_back();
    input2.note.amount = 20000u;

    // Add orchard outputs
    auto& output1 = tx.orchard_part().outputs.emplace_back();
    output1.value = 15000u;
    auto& output2 = tx.orchard_part().outputs.emplace_back();
    output2.value = 10000u;

    // 30000 (inputs) = 25000 (outputs) + 5000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Valid mixed transaction (transparent + orchard)
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    // Transparent inputs
    auto& t_input = tx.transparent_part().inputs.emplace_back();
    t_input.utxo_value = 10000u;

    // Orchard inputs
    auto& o_input = tx.orchard_part().inputs.emplace_back();
    o_input.note.amount = 20000u;

    // Transparent outputs
    auto& t_output = tx.transparent_part().outputs.emplace_back();
    t_output.amount = 15000u;

    // Orchard outputs
    auto& o_output = tx.orchard_part().outputs.emplace_back();
    o_output.value = 10000u;

    // 30000 (inputs) = 25000 (outputs) + 5000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Invalid mixed transaction - inputs < outputs + fee
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    auto& t_input = tx.transparent_part().inputs.emplace_back();
    t_input.utxo_value = 10000u;

    auto& o_input = tx.orchard_part().inputs.emplace_back();
    o_input.note.amount = 5000u;

    auto& t_output = tx.transparent_part().outputs.emplace_back();
    t_output.amount = 10000u;

    auto& o_output = tx.orchard_part().outputs.emplace_back();
    o_output.value = 6000u;

    // 15000 (inputs) < 16000 (outputs) + 5000 (fee) = 21000
    EXPECT_FALSE(ValidateTransaction(tx));
  }

  // Invalid mixed transaction - inputs > outputs + fee
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    auto& t_input = tx.transparent_part().inputs.emplace_back();
    t_input.utxo_value = 20000u;

    auto& o_input = tx.orchard_part().inputs.emplace_back();
    o_input.note.amount = 10000u;

    auto& t_output = tx.transparent_part().outputs.emplace_back();
    t_output.amount = 10000u;

    auto& o_output = tx.orchard_part().outputs.emplace_back();
    o_output.value = 5000u;

    // 30000 (inputs) > 15000 (outputs) + 5000 (fee) = 20000
    EXPECT_FALSE(ValidateTransaction(tx));
  }

  // Valid transaction with multiple orchard inputs and outputs
  {
    ZCashTransaction tx;
    tx.set_fee(10000u);

    // Multiple orchard inputs
    for (uint64_t amount : {10000u, 20000u, 30000u}) {
      auto& input = tx.orchard_part().inputs.emplace_back();
      input.note.amount = amount;
    }

    // Multiple orchard outputs (total = 50000)
    for (uint64_t value : {15000u, 20000u, 15000u}) {
      auto& output = tx.orchard_part().outputs.emplace_back();
      output.value = value;
    }

    // 60000 (inputs) = 50000 (outputs) + 10000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Valid transaction with orchard inputs and transparent output
  {
    ZCashTransaction tx;
    tx.set_fee(5000u);

    auto& input1 = tx.orchard_part().inputs.emplace_back();
    input1.note.amount = 10000u;
    auto& input2 = tx.orchard_part().inputs.emplace_back();
    input2.note.amount = 20000u;

    // Transparent output (orchard to transparent transaction)
    auto& t_output = tx.transparent_part().outputs.emplace_back();
    t_output.amount = 25000u;

    // 30000 (inputs) = 25000 (outputs) + 5000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }

  // Test with large amounts
  {
    ZCashTransaction tx;
    tx.set_fee(1000u);

    auto& input = tx.transparent_part().inputs.emplace_back();
    input.utxo_value = 10000000000u;

    auto& output = tx.transparent_part().outputs.emplace_back();
    output.amount = 9999999000u;

    // 10000000000 (input) = 9999999000 (output) + 1000 (fee)
    EXPECT_TRUE(ValidateTransaction(tx));
  }
#endif  // BUILDFLAG(ENABLE_ORCHARD)
}

}  // namespace brave_wallet
