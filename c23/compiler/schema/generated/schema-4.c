// exact-schema/out/schema.rs
#include "../schema.h"

// Discriminants without a prop have an empty name in the table, so the lookup skips them.
#define PROP_ID_NAMES                                                                                        \
    TEXT("textimageSourceplaceholderaccessibilityLabelcheckeddisabledshowsScrollIndicatorselectablegrouped"  \
         "RowSeparatorlangfocusabletestIdnativeIdtabIndexhreftypeeditablevaluescrollLockedinertaccessibili"  \
         "tyRoleaccessibilityHintaccessibilityValueTextaccessibilityCheckedaccessibilitySelectedaccessibil"  \
         "ityExpandedaccessibilityDisabledaccessibilityLiveaccessibilityBusyaccessibilityHeadingLevelacces"  \
         "sibilityElementsHiddenaccessibilityModalsemanticTagnativeViewModuleNamenativeViewPropsscrollTopv"  \
         "irtualizedinputModeviewportFitinteractiveWidgetsrcsandboxidpopoverpopovertargetpopovertargetacti"  \
         "onaccessibilityKeyShortcutsscrollFollowEndkeyboardDismissModenavigationKeynavigationBackcontextT"  \
         "argetbackgroundMaterialretainFocusswipeIndicatorautocapitalizeautocorrectscrollLeftnavigationPre"  \
         "sentationclosedbyspellcheckemojiPickercontextMagnifyswipeContentswipeLeadingswipeTrailingdestruc"  \
         "tivecommandforcommandnavigationSourcenavigationDetentaccessibilityOrientationtoolbarPlacementhei"  \
         "ghtDragFortransformDragForreorderForlistItemKeyestimatedItemHeightaccessibilityPosInSetaccessibi"  \
         "litySetSizeposterautoplaycontrolsloopmutedpreloadplaysinlinecrossorigincontrolslistdisablepictur"  \
         "einpicturedisableremoteplaybackvolumeplaybackRatecurrentTimepausedpreservesPitchallowsPictureInP"  \
         "icturePlaybackcanStartPictureInPictureAutomaticallyFromInlineentersFullScreenWhenPlaybackBeginse"  \
         "xitsFullScreenWhenPlaybackEndsshowsTimecodesallowsVideoFrameAnalysisrequiresLinearPlaybackprefer"  \
         "redPeakBitRatepreferredForwardBufferDurationautomaticallyWaitsToMinimizeStallingpreventsDisplayS"  \
         "leepDuringVideoPlaybackplaybackVisibilityThresholdmarkupautofocusactionheadTitleheadDescriptionh"  \
         "eadImageheadCanonicalheadRobotsscrollDocumentheadStatusrefreshingviewBoxpreserveAspectRatiopoint"  \
         "sdpathLengthx1y1x2y2bitmapWidthbitmapHeightfxfyfrgradientUnitsgradientTransformspreadMethodoffse"  \
         "tclipPathUnitstextXtextYtextDxtextDymarkerWidthmarkerHeightrefXrefYorientmarkerUnitsmaskUnitsmas"  \
         "kContentUnitspatternUnitspatternContentUnitspatternTransformfeinin2resultstdDeviationfeDxfeDyope"  \
         "ratork1k2k3k4modevaluesedgeModefeRadiustableValuesslopeinterceptamplitudeexponentbaseFrequencynu"  \
         "mOctavesseedstitchTilesfeScalexChannelSelectoryChannelSelectorfeOrderkernelMatrixdivisorbiastarg"  \
         "etXtargetYpreserveAlphasurfaceScalediffuseConstantspecularConstantspecularExponentazimuthelevati"  \
         "onlightXlightYlightZpointsAtXpointsAtYpointsAtZlimitingConeAnglefilterUnitsprimitiveUnitsestimat"  \
         "edItemWidthacceptmultipleminmaxstepscrollRestorationinitialItemCountglassGroupbuttonStylesymbolE"  \
         "ffectValuedatasetnavigationScrollaccessibilityControlshatchscrollStartaccessibilityPressedlistSt"  \
         "ylesharedElementrowsmaxlengthtargetenterKeyHintaccessibilityInvalidaccessibilityDescribedByacces"  \
         "sibilityRequiredaccessibilityHasPopupaccessibilityLabelledByheadEditedtitlecontextPopovercontext"  \
         "PreviewaccessibilityCurrentreorderGroupfocusGuidenamemediaTitlemediaArtistmediaAlbummediaArtwork"  \
         "seekbackwardOffsetseekforwardOffsetcolorSpacecolorTypeautocompletestatusBarStylestatusBarAnimati"  \
         "onaccessibilityValueNowaccessibilityValueMinaccessibilityValueMaxnavigationBarintersectMarginmen"  \
         "uPlacementnavigationSplitmenuRemovelistRowsdisabledStylednavigationGrabberaccessibilityAtomicwak"  \
         "elockmidiInputsfontShorthandnavigationInitialDetentdatetimetimeFormatstartendtextReservationdeco"  \
         "rationsdecorationStylesalertPartdefaultSurfacegroupedActionpartitionappleAllowsBackForwardNaviga"  \
         "tionGesturesappleAllowsMagnificationappleInactiveSchedulingPolicyatomsatomStylesatomFacesreachMa"  \
         "rginorientationlockkeepMountedmenuKeysparagraphDirsaccessibilitySortcolSpanrowSpanscopenavigatio"  \
         "nHistoryreturnPressessystemBarsHiddensvgRelativeFontWeightmenuOrderglassInteractivereltiptipMess"  \
         "agetipImagetipDoneaccessibilityActiveDescendantloadingfetchprioritydecodingsafeAreaExtendsmartQu"  \
         "otessmartDashestextReplacementsearchResultsPlacementspringloaddraggabletransferTexttransferHtmlt"  \
         "ransferTypetransferDatadropAcceptdropRejectliftInsetliftRadiusliftBackgroundtransferPicturestran"  \
         "sferFilestransferNamesscrollInsetAdjustmentscrollIndicatorAdjustmentscrollContentInsetscrollVert"  \
         "icalIndicatorInsetsscrollHorizontalIndicatorInsetslayoutMarginsdirectionalLayoutMarginspreserves"  \
         "SuperviewLayoutMarginsinsetsLayoutMarginsFromSafeArearespectsSystemMinimumLayoutMarginstabBarMin"  \
         "imizenavigationSelectedDetentnavigationDetentRequestprogressiveBlurRadiuskernelUnitLengthtypeSel"  \
         "ectinterestforaudiovisualBackgroundPlaybackPolicyaccessibilityMultiSelectableaccessibilityReadOn"  \
         "lyaccessibilityRowCountaccessibilityColCountaccessibilityRowIndexaccessibilityColIndexaccessibil"  \
         "ityRoleDescriptionaccessibilityDefaultFocusanchorNamepositionAnchorbuttonRoleneutralValueaccessi"  \
         "bilityActionssearchScopeActivationsearchBarPlacementmessageOriginswritingSuggestionsaccessibilit"  \
         "ySpeakAsaccessibilityDetailsseverityscrollClipMargintextAxisaccessibilityInputLabelsaccessibilit"  \
         "yActivationPointappRegionalphaliststartTimeendTimetransferEffectaccessibilityValuemaxZoom")

static uint16_t PROP_ID_ENDS_1[] = {
    4,    15,   26,   44,   51,   59,   79,   89,   108,  112,  121,  127,  135,  143,  147,  151,  159,
    164,  164,  176,  181,  198,  215,  237,  257,  278,  299,  320,  337,  354,  379,  406,  424,  435,
    455,  470,  479,  490,  490,  499,  510,  527,  530,  537,  539,  546,  559,  578,  603,  618,  637,
    650,  664,  677,  695,  706,  720,  734,  745,  755,  777,  785,  795,  806,  820,  832,  844,  857,
    868,  878,  885,  901,  917,  941,  957,  970,  986,  996,  1007, 1026, 1026, 1047, 1067, 1073, 1081,
    1089, 1093, 1098, 1105, 1116, 1127, 1139, 1162, 1183, 1189, 1201, 1212, 1218, 1232, 1262, 1309, 1343,
    1374, 1388, 1412, 1434, 1454, 1484, 1520, 1559, 1586, 1592, 1601, 1607, 1616, 1631, 1640, 1653, 1663,
    1677, 1687, 1697, 1704, 1723, 1729, 1730, 1740, 1740, 1740, 1742, 1744, 1746, 1748, 1759, 1771, 1773,
    1775, 1777, 1790, 1807, 1819, 1825, 1838, 1843, 1848, 1854, 1860, 1871, 1883, 1887, 1891, 1897, 1908,
    1917, 1933, 1945, 1964, 1980, 1982, 1984, 1987, 1993, 2005, 2009, 2013, 2021, 2023, 2025, 2027, 2029,
    2033, 2039, 2047, 2055, 2066, 2071, 2080, 2089, 2097, 2110, 2120, 2124, 2135, 2142, 2158, 2174, 2181,
    2193, 2200, 2204, 2211, 2218, 2231, 2243, 2258, 2274, 2290, 2297, 2306, 2312, 2318, 2324, 2333, 2342,
    2351, 2368, 2379, 2393, 2411, 2417, 2425, 2428, 2431, 2435, 2452, 2468, 2478, 2489, 2506, 2513, 2529,
    2550, 2555, 2566, 2586, 2595, 2608, 2612, 2621, 2627, 2639, 2659, 2683, 2704, 2725, 2748, 2758, 2763,
    2777, 2791, 2811, 2823, 2833, 2837, 2847, 2858, 2868, 2880, 2898, 2915, 2925, 2934, 2946, 2946, 2960,
    2978, 2999, 3020, 3041, 3054, 3069, 3082, 3097, 3107, 3115, 3129, 3146, 3165, 3173, 3183, 3196, 3219,
    3227, 3237, 3242, 3245, 3260, 3271, 3287, 3296, 3310, 3323, 3332, 3372, 3396, 3425, 3430, 3440, 3449,
    3460, 3475, 3486, 3494, 3507, 3524, 3531, 3538, 3543, 3560, 3573, 3589, 3610, 3619, 3635, 3638, 3641,
    3651, 3659, 3666, 3695, 3702, 3715, 3723, 3737, 3748, 3759, 3774, 3796, 3806, 3815, 3827, 3839, 3851,
    3863, 3873, 3883, 3892, 3902, 3916, 3932, 3945, 3958, 3979, 4004, 4022, 4051, 4082, 4095, 4119, 4150,
    4181, 4215, 4229, 4253, 4276, 4297, 4313, 4323, 4334, 4369, 4397, 4418, 4439, 4460, 4481, 4502, 4530,
    4555, 4565, 4579, 4589, 4601, 4621, 4642, 4660, 4674, 4692, 4712, 4732, 4740, 4756, 4764, 4788, 4816,
    4825, 4830, 4834, 4843, 4850, 4864, 4882, 4889,
};
static const struct u16_list PROP_ID_ENDS = {PROP_ID_ENDS_1, 382, 0};

// schema.rs:2294-2294
struct slice generated_prop_id_name(enum generated_prop_id self) {
    return generated_packed_name(PROP_ID_NAMES, PROP_ID_ENDS, self);
}

// schema.rs:2296-2676
struct generated_prop_id_option generated_prop_id_from_name(struct slice name) {
    struct size_option i = generated_packed_find(PROP_ID_NAMES, PROP_ID_ENDS, name);
    if (!i.some || !name.length)
        return (struct generated_prop_id_option){};
    return (struct generated_prop_id_option){true, i.value};
}
