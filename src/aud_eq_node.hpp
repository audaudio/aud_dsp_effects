// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// aud.effects.eq: an equalizer of eight bands in a row, each a filter stage
// of any kind with a switch of its own. The curve an app draws comes from
// aud_dsp_effects_eq_response, which reads the same settings through the
// same factors as the node.

#ifndef AUD_EQ_NODE_HPP
#define AUD_EQ_NODE_HPP

#include <cstdint>

#include "aud_dsp_effects.h"
#include "aud_effects_filter.hpp"
#include "aud_effects_node.hpp"

namespace aud_effects {

// The five parameters of a band: `ID` ends their ids, `NUMBER` their names.
#define AUD_EQ_BAND(ID, NUMBER, TYPE, FREQUENCY)                              \
  {sizeof(AudParamDescriptor), "on" ID, "On " NUMBER, "", 0.0f, 1.0f, 0.0f,   \
   kBoolean, 0, 0},                                                           \
      {sizeof(AudParamDescriptor), "type" ID, "Type " NUMBER, "", 0.0f,       \
       static_cast<float>(AUD_EQ_NUM_TYPES - 1), static_cast<float>(TYPE),    \
       kStepped, AUD_EQ_NUM_TYPES, 0},                                        \
      {sizeof(AudParamDescriptor), "frequency" ID, "Frequency " NUMBER, "Hz", \
       20.0f, 20000.0f, FREQUENCY, kRamped, 0, 0},                            \
      {sizeof(AudParamDescriptor), "gain" ID, "Gain " NUMBER, "dB", -18.0f,   \
       18.0f, 0.0f, kRamped, 0, 0},                                           \
      {sizeof(AudParamDescriptor), "quality" ID, "Quality " NUMBER, "", 0.1f, \
       10.0f, 0.7071f, kRamped, 0, 0}

// The parameters of the node by index (see AUD_EQ_PARAM_*): their ranges
// and defaults hold here and nowhere else.
constexpr AudParamDescriptor kEqParams[AUD_EQ_NUM_PARAMS] = {
    AUD_EQ_BAND("0", "1", AUD_EQ_TYPE_LOW_CUT, 40.0f),
    AUD_EQ_BAND("1", "2", AUD_EQ_TYPE_LOW_SHELF, 120.0f),
    AUD_EQ_BAND("2", "3", AUD_EQ_TYPE_PEAK, 300.0f),
    AUD_EQ_BAND("3", "4", AUD_EQ_TYPE_PEAK, 800.0f),
    AUD_EQ_BAND("4", "5", AUD_EQ_TYPE_PEAK, 2000.0f),
    AUD_EQ_BAND("5", "6", AUD_EQ_TYPE_PEAK, 5000.0f),
    AUD_EQ_BAND("6", "7", AUD_EQ_TYPE_HIGH_SHELF, 8000.0f),
    AUD_EQ_BAND("7", "8", AUD_EQ_TYPE_HIGH_CUT, 18000.0f),
    kBypassParam,
};

#undef AUD_EQ_BAND

// The types of a band are the kinds of a filter stage.
static_assert(static_cast<int>(AUD_EQ_NUM_TYPES) ==
              static_cast<int>(kFilterNumKinds));

// The setting of a band whose parameter `p` (AUD_EQ_PARAM_*) is `value(p)`.
template <class Value>
AudFilterSetting eqSetting(Value value) {
  AudFilterSetting setting;
  setting.on = value(AUD_EQ_PARAM_ON) > 0.5f;
  setting.kind =
      static_cast<int>(std::floor(value(AUD_EQ_PARAM_TYPE) + 0.5f));
  setting.frequency = value(AUD_EQ_PARAM_FREQUENCY);
  setting.gain = value(AUD_EQ_PARAM_GAIN);
  setting.quality = value(AUD_EQ_PARAM_QUALITY);
  return setting;
}

// One instance of aud.effects.eq.
class AudEqNode : public AudEffectNode {
 public:
  // Creates a node with the parameters at their defaults.
  AudEqNode(const AudNodeDescriptor* descriptor, const AudHostApi* host);

 protected:
  int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                   uint32_t outputs) override;
  void clear() override;
  void renderFrames(const AudProcessContext& context, const AudAudioBus& in,
                    const AudAudioBus& out, uint32_t offset,
                    uint32_t frames) override;
  uint32_t computeTail() const override;

 private:
  // The setting of `band` at frame `i` of the sub-range.
  AudFilterSetting settingAt(uint32_t band, uint32_t i) const;

  AudFilterStage stages_[AUD_EQ_NUM_BANDS];
};

}  // namespace aud_effects

#endif  // AUD_EQ_NODE_HPP
