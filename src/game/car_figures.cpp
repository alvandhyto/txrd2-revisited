#include "game/car_figures.hpp"

#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/tuned_spec.hpp"

namespace txrd2r {

namespace {
constexpr u32 kWeightValue = 757, kDisplacementValue = 758, kPowerValue = 760, kTorqueValue = 761, kNoValue = 786;
}

CarFigures car_figures(const TextBank& bank, const CarSpec& car, const std::vector<u8>& record)
{
    constexpr int kSecretState = 2;
    const bool secret = record.size() > 0xC4 && record[0xC4] == kSecretState;
    const TunedSpec now = tuned_spec(car, record);
    const auto whole = [](float v) { return TextArg::num(static_cast<int>(v)); };
    const TextArg black = TextArg::num(0);
    const auto told = [&](float stock, u32 format, const std::vector<TextArg>& args) {
        return stock >= 1.0f && !secret ? format_text(bank.string(format), args) : bank.string(kNoValue);
    };
    const int tenths = static_cast<int>(now.torque_tenths);
    return {told(car.displacement, kDisplacementValue, {whole(car.displacement), black}),
            told(car.weight, kWeightValue, {whole(now.weight), black}),
            told(car.power, kPowerValue, {whole(now.power), black, black, whole(now.power_rpm), black}),
            told(10.0f * car.torque, kTorqueValue, {TextArg::num(tenths / 10), TextArg::num(tenths % 10), black, black, whole(now.torque_rpm), black})};
}

bool has_turbo(const CarSpec& car, const std::vector<u8>& record) { return car.aspiration != 0 || (record.size() > 0x11 && record[0x11] != 0); }

} // namespace txrd2r
