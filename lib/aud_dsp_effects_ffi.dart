// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

/// The native side of the effects on top of `aud_dsp_effects.dart`: the
/// registration of the nodes with an engine and the curve of the equalizer,
/// recorded for the link hook.
library;

export 'aud_dsp_effects.dart';
export 'src/aud_dsp_effects_ffi.dart';
export 'src/aud_equalizer_response.dart';
