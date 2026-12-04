/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: OptionsMenu.cpp //////////////////////////////////////////////////////////////////////////
// Author: Colin Day, October 2001
// Description: options menu window callbacks
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "gamespy/ghttp/ghttp.h"

#include "Common/AudioAffect.h"
#include "Common/AudioSettings.h"
#include "Common/GameAudio.h"
#include "Common/GameEngine.h"
#include "Common/OptionPreferences.h"
#include "Common/GameLOD.h"
#include "Common/Recorder.h"
#include "Common/Registry.h"
#include "Common/version.h"

#include "GameClient/ClientInstance.h"
#include "GameClient/GameClient.h"
#include "GameClient/InGameUI.h"
#include "GameClient/LookAtXlat.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetRadioButton.h"
#include "GameClient/GadgetSlider.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/Shell.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Mouse.h"
#include "GameClient/GameText.h"
#include "GameClient/Display.h"
#include "GameClient/IMEManager.h"
#include "GameClient/ShellHooks.h"
#include "GameClient/GUICallbacks.h"
#include "GameClient/GlobalLanguage.h"
#include "GameNetwork/FirewallHelper.h"
#include "GameNetwork/IPEnumeration.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "Common/GameUtility.h" // Remaster
#include "Common/Player.h" // Remaster
#include "GameClient/ControlBar.h" // Remaster
#include "GameClient/GadgetListBox.h" // Remaster
#include "GameClient/GadgetPushButton.h" // Remaster
#include "GameClient/MetaEvent.h" // Remaster
#include <algorithm> // Remaster
#include <vector> // Remaster
#include "GameLogic/GameLogic.h"
#include "GameLogic/ScriptEngine.h"
#include "WWDownload/Registry.h"
#include "GameClient/MessageBox.h"

#include "WW3D2/ww3d.h"
#include "WW3D2/texturefilter.h"

// This is for non-RC builds only!!!
#define VERBOSE_VERSION L"Release"



static NameKeyType		comboBoxOnlineIPID	= NAMEKEY_INVALID;
static GameWindow *		comboBoxOnlineIP		= nullptr;

static NameKeyType		comboBoxLANIPID	= NAMEKEY_INVALID;
static GameWindow *		comboBoxLANIP		= nullptr;

static NameKeyType    comboBoxAntiAliasingID   = NAMEKEY_INVALID;
static GameWindow *   comboBoxAntiAliasing     = nullptr;

static NameKeyType    comboBoxResolutionID      = NAMEKEY_INVALID;
static GameWindow *   comboBoxResolution       = nullptr;

static NameKeyType    comboBoxDetailID      = NAMEKEY_INVALID;
static GameWindow *   comboBoxDetail        = nullptr;

static NameKeyType		checkAlternateMouseID	= NAMEKEY_INVALID;
static GameWindow *		checkAlternateMouse		= nullptr;

static NameKeyType		checkRetaliationID	= NAMEKEY_INVALID;
static GameWindow *		checkRetaliation		= nullptr;

static NameKeyType		checkDoubleClickAttackMoveID	= NAMEKEY_INVALID;
static GameWindow *		checkDoubleClickAttackMove		= nullptr;

static GameWindow *		checkCenteredHud		= nullptr; // Remaster @feature HudScaling check box, made in code
static GameWindow *		buttonRenderer		= nullptr; // Remaster @feature Renderer selector, made in code
static Bool						rendererModern		= TRUE;
static GameWindow *		buttonTextures		= nullptr; // Remaster @feature HD textures selector, made in code
static Bool						texturesHD			= TRUE;
static GameWindow *		buttonMovies		= nullptr; // Remaster @feature HD cutscenes selector, made in code
static Bool						moviesHD			= TRUE;
static GameWindow *		buttonInterface		= nullptr; // Remaster @feature HD interface selector, made in code
static Bool						interfaceHD		= TRUE;
static void updateHDContentButton();	// Remaster @feature HD Content page, below

static NameKeyType		sliderScrollSpeedID	= NAMEKEY_INVALID;
static GameWindow *		sliderScrollSpeed		= nullptr;

static NameKeyType    checkLanguageFilterID = NAMEKEY_INVALID;
static GameWindow *   checkLanguageFilter   = nullptr;

static NameKeyType		checkUseCameraID		= NAMEKEY_INVALID;
static GameWindow *		checkUseCamera			= nullptr;

static NameKeyType		checkSaveCameraID		= NAMEKEY_INVALID;
static GameWindow *		checkSaveCamera			= nullptr;

static NameKeyType		checkDrawAnchorID		= NAMEKEY_INVALID;
static GameWindow *		checkDrawAnchor			= nullptr;

static NameKeyType		checkMoveAnchorID		= NAMEKEY_INVALID;
static GameWindow *		checkMoveAnchor			= nullptr;

static NameKeyType		buttonFirewallRefreshID	= NAMEKEY_INVALID;
static GameWindow *		buttonFirewallRefresh		= nullptr;
//
//static NameKeyType    checkAudioHardwareID = NAMEKEY_INVALID;
//static GameWindow *   checkAudioHardware   = nullptr;
//
//static NameKeyType    checkAudioSurroundID = NAMEKEY_INVALID;
//static GameWindow *   checkAudioSurround   = nullptr;
////volume controls
//
static NameKeyType    sliderMusicVolumeID = NAMEKEY_INVALID;
static GameWindow *   sliderMusicVolume   = nullptr;

static NameKeyType    sliderSFXVolumeID = NAMEKEY_INVALID;
static GameWindow *   sliderSFXVolume   = nullptr;

static NameKeyType    sliderVoiceVolumeID = NAMEKEY_INVALID;
static GameWindow *   sliderVoiceVolume   = nullptr;

static NameKeyType    sliderGammaID = NAMEKEY_INVALID;
static GameWindow *   sliderGamma = nullptr;

//Advanced Options Screen
static NameKeyType    WinAdvancedDisplayID      = NAMEKEY_INVALID;
static GameWindow *   WinAdvancedDisplay				= nullptr;

static NameKeyType    ButtonAdvancedAcceptID      = NAMEKEY_INVALID;
static GameWindow *   ButtonAdvancedAccept				= nullptr;

static NameKeyType    ButtonAdvancedCancelID      = NAMEKEY_INVALID;
static GameWindow *   ButtonAdvancedCancel				= nullptr;

static NameKeyType    sliderTextureResolutionID = NAMEKEY_INVALID;
static GameWindow *   sliderTextureResolution = nullptr;

static NameKeyType    sliderParticleCapID = NAMEKEY_INVALID;
static GameWindow *   sliderParticleCap = nullptr;

static NameKeyType    check3DShadowsID = NAMEKEY_INVALID;
static GameWindow *   check3DShadows   = nullptr;

static NameKeyType    check2DShadowsID = NAMEKEY_INVALID;
static GameWindow *   check2DShadows   = nullptr;

static NameKeyType    checkCloudShadowsID = NAMEKEY_INVALID;
static GameWindow *   checkCloudShadows   = nullptr;

static NameKeyType    checkGroundLightingID = NAMEKEY_INVALID;
static GameWindow *   checkGroundLighting   = nullptr;

static NameKeyType    checkSmoothWaterID = NAMEKEY_INVALID;
static GameWindow *   checkSmoothWater   = nullptr;

static NameKeyType    checkBuildingOcclusionID = NAMEKEY_INVALID;
static GameWindow *   checkBuildingOcclusion   = nullptr;

static NameKeyType    checkPropsID = NAMEKEY_INVALID;
static GameWindow *   checkProps   = nullptr;

static NameKeyType    checkExtraAnimationsID = NAMEKEY_INVALID;
static GameWindow *   checkExtraAnimations   = nullptr;

static NameKeyType    checkNoDynamicLodID = NAMEKEY_INVALID;
static GameWindow *   checkNoDynamicLod   = nullptr;

static NameKeyType    checkUnlockFpsID = NAMEKEY_INVALID;
static GameWindow *   checkUnlockFps   = nullptr;

static NameKeyType    checkHeatEffectsID = NAMEKEY_INVALID;
static GameWindow *   checkHeatEffects   = nullptr;

/*

static NameKeyType    radioHighID = NAMEKEY_INVALID;
static GameWindow *   radioHigh   = nullptr;
static NameKeyType    radioMediumID = NAMEKEY_INVALID;
static GameWindow *   radioMedium   = nullptr;
static NameKeyType    radioLowID = NAMEKEY_INVALID;
static GameWindow *   radioLow   = nullptr;

*/

DisplaySettings oldDispSettings, newDispSettings;
Bool dispChanged = FALSE;
extern Int timer;
extern void DoResolutionDialog();
static Bool ignoreSelected = FALSE;
WindowLayout *OptionsLayout = nullptr;

static OptionPreferences *pref = nullptr;

static void setDefaults()
{
	constexpr const Bool ModifyDisplaySettings = FALSE;

	// Remaster @feature Renderer selector: DX11 is the default.
	rendererModern = TRUE;
	if (buttonRenderer)
		GadgetButtonSetText( buttonRenderer, UnicodeString( L"DX11" ) );
	texturesHD = TRUE;
	if (buttonTextures)
		GadgetButtonSetText( buttonTextures, UnicodeString( L"HD" ) );
	moviesHD = TRUE;
	if (buttonMovies)
		GadgetButtonSetText( buttonMovies, UnicodeString( L"HD" ) );
	interfaceHD = TRUE;
	if (buttonInterface)
		GadgetButtonSetText( buttonInterface, UnicodeString( L"HD" ) );
	updateHDContentButton();

	//-------------------------------------------------------------------------------------------------
	// provider type
//	GadgetCheckBoxSetChecked(checkAudioHardware, FALSE);

	//-------------------------------------------------------------------------------------------------
	// speaker type
//	GadgetCheckBoxSetChecked(checkAudioSurround, FALSE);

	//-------------------------------------------------------------------------------------------------
	// language filter
	GadgetCheckBoxSetChecked( checkLanguageFilter, TRUE );

	if constexpr (ModifyDisplaySettings)
	{
	//-------------------------------------------------------------------------------------------------
	// LOD
	if ((TheGameLogic->isInGame() == FALSE) || (TheGameLogic->isInShellGame() == TRUE))
	{
		GadgetComboBoxSetSelectedPos(comboBoxDetail, (Int)TheGameLODManager->getRecommendedStaticLODLevel());
	}

	//-------------------------------------------------------------------------------------------------
	// Resolution
	//Find index of 800x600 mode.
	if ((TheGameLogic->isInGame() == FALSE || TheGameLogic->isInShellGame() == TRUE) && !TheGameSpyInfo) {
		Int numResolutions = TheDisplay->getDisplayModeCount();
		Int defaultResIndex=0;
		for( Int i = 0; i < numResolutions; ++i )
		{	Int xres,yres,bitDepth;
			TheDisplay->getDisplayModeDescription(i,&xres,&yres,&bitDepth);
			if (xres == DEFAULT_DISPLAY_WIDTH && yres == DEFAULT_DISPLAY_HEIGHT)	//keep track of default mode in case we need it.
			{	defaultResIndex=i;
				break;
			}
		}
		GadgetComboBoxSetSelectedPos( comboBoxResolution, defaultResIndex );	//should be 800x600 (our lowest supported mode)
	}
	}

	//-------------------------------------------------------------------------------------------------
	// Mouse Mode
	GadgetCheckBoxSetChecked(checkAlternateMouse, FALSE);
	GadgetCheckBoxSetChecked(checkRetaliation, TRUE );
	GadgetCheckBoxSetChecked( checkDoubleClickAttackMove, FALSE );

	//-------------------------------------------------------------------------------------------------
//	// scroll speed val
	Int scrollPos = (Int)(TheGlobalData->m_keyboardDefaultScrollFactor*100.0f);
	GadgetSliderSetPosition( sliderScrollSpeed, scrollPos );


	Int valMin, valMax;

	//-------------------------------------------------------------------------------------------------
	// slider music volume
	GadgetSliderGetMinMax(sliderMusicVolume,&valMin, &valMax);
	GadgetSliderSetPosition(sliderMusicVolume,REAL_TO_INT(TheAudio->getAudioSettings()->m_defaultMusicVolume * 100.0f));

	//-------------------------------------------------------------------------------------------------
	// slider SFX volume
	GadgetSliderGetMinMax(sliderSFXVolume,&valMin, &valMax);
	Real maxVolume = MAX( TheAudio->getAudioSettings()->m_defaultSoundVolume, TheAudio->getAudioSettings()->m_default3DSoundVolume );
	GadgetSliderSetPosition( sliderSFXVolume, REAL_TO_INT( maxVolume * 100.0f ) );

	//-------------------------------------------------------------------------------------------------
	// slider Voice volume
	GadgetSliderGetMinMax(sliderVoiceVolume,&valMin, &valMax);
	GadgetSliderSetPosition(sliderVoiceVolume, REAL_TO_INT(TheAudio->getAudioSettings()->m_defaultSpeechVolume * 100.0f));

	//-------------------------------------------------------------------------------------------------
 	// slider Gamma
 	GadgetSliderGetMinMax(sliderGamma,&valMin, &valMax);
 	GadgetSliderSetPosition(sliderGamma, ((valMax - valMin) / 2 + valMin));

	if constexpr (ModifyDisplaySettings)
	{
	if ((TheGameLogic->isInGame() == FALSE) || (TheGameLogic->isInShellGame() == TRUE))
	{
		//-------------------------------------------------------------------------------------------------
		// Texture resolution slider
		//
		Int	txtFact=TheGameLODManager->getRecommendedTextureReduction();

		GadgetSliderSetPosition( sliderTextureResolution, 2-txtFact);

		//-------------------------------------------------------------------------------------------------
 		// 3D Shadows checkbox
		//
		GadgetCheckBoxSetChecked( check3DShadows, TheGlobalData->m_useShadowVolumes);

		//-------------------------------------------------------------------------------------------------
 		// 2D Shadows checkbox
		//
		GadgetCheckBoxSetChecked( check2DShadows, TheGlobalData->m_useShadowDecals);

		//-------------------------------------------------------------------------------------------------
 		// Cloud Shadows checkbox
		//
		GadgetCheckBoxSetChecked( checkCloudShadows, TheGlobalData->m_useCloudMap);

		//-------------------------------------------------------------------------------------------------
 		// Ground Lighting (lightmap) checkbox
		//
		GadgetCheckBoxSetChecked( checkGroundLighting, TheGlobalData->m_useLightMap);

		//-------------------------------------------------------------------------------------------------
 		// Smooth Water Border checkbox
		//
		GadgetCheckBoxSetChecked( checkSmoothWater, TheGlobalData->m_showSoftWaterEdge);

		//-------------------------------------------------------------------------------------------------
 		// Extra Animations (tree sway and buildups) checkbox
		//
		GadgetCheckBoxSetChecked( checkExtraAnimations, !TheGlobalData->m_useDrawModuleLOD);

		//-------------------------------------------------------------------------------------------------
 		// DisableDynamicLOD
		//
		GadgetCheckBoxSetChecked( checkNoDynamicLod, !TheGlobalData->m_enableDynamicLOD);

		//-------------------------------------------------------------------------------------------------
 		// Disable FPS Limit
		//
		GadgetCheckBoxSetChecked( checkUnlockFps, !TheGlobalData->m_useFpsLimit);

		//-------------------------------------------------------------------------------------------------
 		// Heat Effects
		//
		GadgetCheckBoxSetChecked( checkHeatEffects, TheGlobalData->m_useHeatEffects);

		//-------------------------------------------------------------------------------------------------
 		// Building Occlusion checkbox
		//
		GadgetCheckBoxSetChecked( checkBuildingOcclusion, TheGlobalData->m_enableBehindBuildingMarkers);

		//-------------------------------------------------------------------------------------------------
 		// Particle Cap slider
		//
		GadgetSliderSetPosition( sliderParticleCap, TheGlobalData->m_maxParticleCount);

		//-------------------------------------------------------------------------------------------------
 		// Trees and Shrubs
		//
		GadgetCheckBoxSetChecked( checkProps, TheGlobalData->m_useTrees);
	}
	}
}

static void saveOptions()
{
	Int index;
	Int val;
	//-------------------------------------------------------------------------------------------------
//	// provider type
//	Bool isChecked = GadgetCheckBoxIsChecked(checkAudioHardware);
//	TheAudio->setHardwareAccelerated(isChecked);
//	(*pref)["3DAudioProvider"] = TheAudio->getProviderName(TheAudio->getSelectedProvider());
//
	//-------------------------------------------------------------------------------------------------
//	// speaker type
	//	isChecked = GadgetCheckBoxIsChecked(checkAudioSurround);
	//	TheAudio->setSpeakerSurround(isChecked);
	//	(*pref)["SpeakerType"] = TheAudio->translateUnsignedIntToSpeakerType(TheAudio->getSpeakerType());
	//
	//-------------------------------------------------------------------------------------------------
	// language filter
	if( GadgetCheckBoxIsChecked( checkLanguageFilter ) )
	{
			//GadgetCheckBoxSetChecked( checkLanguageFilter, true);
			TheWritableGlobalData->m_languageFilterPref = true;
			(*pref)["LanguageFilter"] = "true";
	}
	else
	{
			//GadgetCheckBoxSetChecked( checkLanguageFilter, false);
			TheWritableGlobalData->m_languageFilterPref = false;
			(*pref)["LanguageFilter"] = "false";
	}


	//-------------------------------------------------------------------------------------------------
	// Custom game detail settings.
	GadgetComboBoxGetSelectedPos( comboBoxDetail, &index );
	if (index == STATIC_GAME_LOD_CUSTOM)
	{
 		//-------------------------------------------------------------------------------------------------
 		// Texture resolution slider
		{
		 		val = 2 - GadgetSliderGetPosition(sliderTextureResolution);

				AsciiString prefString;
				prefString.format("%d",val);
				(*pref)["TextureReduction"] = prefString;

				TheWritableGlobalData->m_textureReductionFactor = val;
				TheGameClient->setTextureLOD(val);
		}

		TheWritableGlobalData->m_useShadowVolumes = GadgetCheckBoxIsChecked( check3DShadows );
		(*pref)["UseShadowVolumes"] = TheWritableGlobalData->m_useShadowVolumes ? "yes" : "no";

		TheWritableGlobalData->m_useShadowDecals = GadgetCheckBoxIsChecked( check2DShadows );
		(*pref)["UseShadowDecals"] = TheWritableGlobalData->m_useShadowDecals ? "yes" : "no";

		TheWritableGlobalData->m_useCloudMap = GadgetCheckBoxIsChecked( checkCloudShadows );
		(*pref)["UseCloudMap"] = TheGlobalData->m_useCloudMap ? "yes" : "no";

		TheWritableGlobalData->m_useLightMap = GadgetCheckBoxIsChecked( checkGroundLighting );
		(*pref)["UseLightMap"] = TheGlobalData->m_useLightMap ? "yes" : "no";

		TheWritableGlobalData->m_showSoftWaterEdge = GadgetCheckBoxIsChecked( checkSmoothWater );
		(*pref)["ShowSoftWaterEdge"] = TheGlobalData->m_showSoftWaterEdge ? "yes" : "no";

		TheWritableGlobalData->m_useDrawModuleLOD = !GadgetCheckBoxIsChecked( checkExtraAnimations );
		TheWritableGlobalData->m_useTreeSway = !TheWritableGlobalData->m_useDrawModuleLOD;	//borrow same setting.
		(*pref)["ExtraAnimations"] = TheGlobalData->m_useDrawModuleLOD ? "no" : "yes";

		TheWritableGlobalData->m_enableDynamicLOD = !GadgetCheckBoxIsChecked( checkNoDynamicLod );
		(*pref)["DynamicLOD"] = TheGlobalData->m_enableDynamicLOD ? "yes" : "no";

		TheWritableGlobalData->m_useHeatEffects = GadgetCheckBoxIsChecked( checkHeatEffects );
		(*pref)["HeatEffects"] = TheGlobalData->m_useHeatEffects ? "yes" : "no";

		// Never write this out
		//TheWritableGlobalData->m_useFpsLimit = !GadgetCheckBoxIsChecked( checkUnlockFps );
		//(*pref)["FPSLimit"] = TheGlobalData->m_useFpsLimit ? "yes" : "no";

		TheWritableGlobalData->m_enableBehindBuildingMarkers = GadgetCheckBoxIsChecked( checkBuildingOcclusion );
		(*pref)["BuildingOcclusion"] = TheWritableGlobalData->m_enableBehindBuildingMarkers ? "yes" : "no";

		TheWritableGlobalData->m_useTrees = GadgetCheckBoxIsChecked( checkProps);
		(*pref)["ShowTrees"] = TheWritableGlobalData->m_useTrees ? "yes" : "no";

 		//-------------------------------------------------------------------------------------------------
		// Particle Cap slider
		{
				AsciiString prefString;

		 		val = GadgetSliderGetPosition(sliderParticleCap);

				prefString.format("%d",val);
				(*pref)["MaxParticleCount"] = prefString;

				TheWritableGlobalData->m_maxParticleCount = val;
		}
	}

	//-------------------------------------------------------------------------------------------------
	// LOD
	if (comboBoxDetail && comboBoxDetail->winGetEnabled())
	{
		GadgetComboBoxGetSelectedPos( comboBoxDetail, &index );
		const Bool levelChanged = TheGameLODManager->setStaticLODLevel((StaticGameLODLevel)index);

		if (levelChanged)
			(*pref)["StaticGameLOD"] = TheGameLODManager->getStaticGameLODLevelName(TheGameLODManager->getStaticLODLevel());
	}

	//-------------------------------------------------------------------------------------------------
	// IP address
	if (comboBoxLANIP && comboBoxLANIP->winGetEnabled())
	{
		UnsignedInt ip;
		GadgetComboBoxGetSelectedPos(comboBoxLANIP, &index);
		if (index>=0 && TheGlobalData)
		{
			ip = (UnsignedInt)(uintptr_t)GadgetComboBoxGetItemData(comboBoxLANIP, index);
			TheWritableGlobalData->m_defaultIP = ip;
			pref->setLANIPAddress(ip);
		}
	}

	if (comboBoxOnlineIP && comboBoxOnlineIP->winGetEnabled())
	{
		UnsignedInt ip;
		GadgetComboBoxGetSelectedPos(comboBoxOnlineIP, &index);
		if (index>=0)
		{
			ip = (UnsignedInt)(uintptr_t)GadgetComboBoxGetItemData(comboBoxOnlineIP, index);
			pref->setOnlineIPAddress(ip);
		}
	}

	//-------------------------------------------------------------------------------------------------
	// Firewall Port Override
	GameWindow *textEntryFirewallPortOverride = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY("OptionsMenu.wnd:TextEntryFirewallPortOverride"));
	if (textEntryFirewallPortOverride && textEntryFirewallPortOverride->winGetEnabled())
	{
		UnicodeString uStr = GadgetTextEntryGetText(textEntryFirewallPortOverride);
		AsciiString aStr;
		aStr.translate(uStr);
		Int portOverride = atoi(aStr.str());
		if (portOverride < 0 || portOverride > 65535)
			portOverride = 0;
		if (TheGlobalData->m_firewallPortOverride != portOverride)
		{	TheWritableGlobalData->m_firewallPortOverride = portOverride;
		    aStr.format("%d", portOverride);
			(*pref)["FirewallPortOverride"] = aStr;
		}
	}

	//-------------------------------------------------------------------------------------------------
	// antialiasing
  GadgetComboBoxGetSelectedPos(comboBoxAntiAliasing, &index);
  if( index >= 0 )
  {
		Int mode = WW3D::MULTISAMPLE_MODE_NONE;

		// TheSuperHackers @info We are converting comboBox entry position to MultiSampleModeEnum values
		index = clamp((int)OptionPreferences::AntiAliasingMode_OFF, index, (int)OptionPreferences::AntiAliasingMode_MSAA_8X);
		mode = (index > 0) ? 1 << index : 0;

		TheWritableGlobalData->m_antiAliasLevel = mode;
    AsciiString prefString;
		prefString.format("%d", mode);
		(*pref)["AntiAliasing"] = prefString;
  }

	//-------------------------------------------------------------------------------------------------
	// texture filter mode
	val = pref->getTextureFilterMode();
	if (val >= 0)
	{
		val = clamp((int)TextureFilterClass::TEXTURE_FILTER_NONE, val, (int)TextureFilterClass::TEXTURE_FILTER_ANISOTROPIC);

		TheWritableGlobalData->m_textureFilteringMode = val;
		AsciiString prefString;
		prefString = TextureFilterClass::TextureFilterModeString[val];
		(*pref)["TextureFilter"] = prefString;
	}

	//-------------------------------------------------------------------------------------------------
	// anisotropy level
	val = pref->getTextureAnisotropyLevel();
	if (val >= 0)
	{
		val = clamp((int)TextureFilterClass::TEXTURE_FILTER_ANISOTROPIC_2X, val, (int)TextureFilterClass::TEXTURE_FILTER_ANISOTROPIC_16X);

		TheWritableGlobalData->m_textureAnisotropyLevel = val;
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["AnisotropyLevel"] = prefString;
	}

	//-------------------------------------------------------------------------------------------------
	// mouse mode
	TheWritableGlobalData->m_useAlternateMouse = GadgetCheckBoxIsChecked(checkAlternateMouse);
	(*pref)["UseAlternateMouse"] = TheWritableGlobalData->m_useAlternateMouse ? "yes" : "no";

	// TheSuperHackers @todo Add check box ?
	{
		Bool useRightMouseScrollWithAlternateMouse = pref->getRightMouseScrollWithAlternateMouseEnabled();
		(*pref)["UseRightMouseScrollWithAlternateMouse"] = useRightMouseScrollWithAlternateMouse ? "yes" : "no";
		TheWritableGlobalData->m_useRightMouseScrollWithAlternateMouse = useRightMouseScrollWithAlternateMouse;
	}

	TheWritableGlobalData->m_clientRetaliationModeEnabled = GadgetCheckBoxIsChecked(checkRetaliation);
	(*pref)["Retaliation"] = TheWritableGlobalData->m_clientRetaliationModeEnabled? "yes" : "no";

	TheWritableGlobalData->m_doubleClickAttackMove = GadgetCheckBoxIsChecked( checkDoubleClickAttackMove );
	(*pref)["UseDoubleClickAttackMove"] = TheWritableGlobalData->m_doubleClickAttackMove ? "yes" : "no";

	// TheSuperHackers @todo Add combo box ?
	{
		CursorCaptureMode mode = pref->getCursorCaptureMode();
		(*pref)["CursorCaptureEnabledInWindowedGame"] = (mode & CursorCaptureMode_EnabledInWindowedGame) ? "yes" : "no";
		(*pref)["CursorCaptureEnabledInWindowedMenu"] = (mode & CursorCaptureMode_EnabledInWindowedMenu) ? "yes" : "no";
		(*pref)["CursorCaptureEnabledInFullscreenGame"] = (mode & CursorCaptureMode_EnabledInFullscreenGame) ? "yes" : "no";
		(*pref)["CursorCaptureEnabledInFullscreenMenu"] = (mode & CursorCaptureMode_EnabledInFullscreenMenu) ? "yes" : "no";
		TheMouse->setCursorCaptureMode(mode);
	}

	// TheSuperHackers @todo Add combo box ?
	{
		ScreenEdgeScrollMode mode = pref->getScreenEdgeScrollMode();
		(*pref)["ScreenEdgeScrollEnabledInWindowedApp"] = (mode & ScreenEdgeScrollMode_EnabledInWindowedApp) ? "yes" : "no";
		(*pref)["ScreenEdgeScrollEnabledInFullscreenApp"] = (mode & ScreenEdgeScrollMode_EnabledInFullscreenApp) ? "yes" : "no";
		TheLookAtTranslator->setScreenEdgeScrollMode(mode);
	}

	// TheSuperHackers @todo Add checkbox ?
	{
		Bool enabled = pref->getPlayerObserverEnabled();
		(*pref)["PlayerObserverEnabled"] = enabled ? "yes" : "no";
		TheWritableGlobalData->m_enablePlayerObserver = enabled;
	}

	// TheSuperHackers @todo Add checkbox ?
	{
		Bool enabled = pref->getArchiveReplaysEnabled();
		(*pref)["ArchiveReplays"] = enabled ? "yes" : "no";
		TheRecorder->setArchiveEnabled(enabled);
	}

	//-------------------------------------------------------------------------------------------------
	// scroll speed val
	val = GadgetSliderGetPosition(sliderScrollSpeed);
	if(val > 0)
	{
		TheWritableGlobalData->m_keyboardScrollFactor = val/100.0f;
		DEBUG_LOG(("Scroll Speed val %d, keyboard scroll factor %f", val, TheGlobalData->m_keyboardScrollFactor));
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["ScrollFactor"] = prefString;
	}

	//-------------------------------------------------------------------------------------------------
	// draw scroll anchor
	{
		if( TheInGameUI->getDrawRMBScrollAnchor() )
				(*pref)["DrawScrollAnchor"] = "yes";
		else
				(*pref)["DrawScrollAnchor"] = "no";
	}

	//-------------------------------------------------------------------------------------------------
	// move scroll anchor
	{
		if( TheInGameUI->getMoveRMBScrollAnchor() )
				(*pref)["MoveScrollAnchor"] = "yes";
		else
				(*pref)["MoveScrollAnchor"] = "no";
	}

	//-------------------------------------------------------------------------------------------------
	// slider music volume
	val = GadgetSliderGetPosition(sliderMusicVolume);
	if(val != -1)
	{
    AsciiString prefString;
    prefString.format("%d", val);
    (*pref)["MusicVolume"] = prefString;
    TheAudio->setVolume(val / 100.0f, (AudioAffect) (AudioAffect_Music | AudioAffect_SystemSetting));
	}

	//-------------------------------------------------------------------------------------------------
	// slider SFX volume
	val = GadgetSliderGetPosition(sliderSFXVolume);
	if(val != -1)
	{
		//Both 2D and 3D sound effects are sharing the same slider. However, there is a
		//relative slider that gets applied to one of these values to lower that sound volume.
		Real sound2DVolume = val / 100.0f;
		Real sound3DVolume = val / 100.0f;
		Real relative2DVolume = TheAudio->getAudioSettings()->m_relative2DVolume;
		relative2DVolume = MIN( 1.0f, MAX( -1.0, relative2DVolume ) );
		if( relative2DVolume < 0.0f )
		{
			//Lower the 2D volume
			sound2DVolume *= 1.0f + relative2DVolume;
		}
		else
		{
			//Lower the 3D volume
			sound3DVolume *= 1.0f - relative2DVolume;
		}

		//Apply the sound volumes in the audio system now.
    TheAudio->setVolume( sound2DVolume, (AudioAffect) (AudioAffect_Sound | AudioAffect_SystemSetting) );
		TheAudio->setVolume( sound3DVolume, (AudioAffect) (AudioAffect_Sound3D | AudioAffect_SystemSetting) );

		//Save the settings in the options.ini.
    AsciiString prefString;
    prefString.format("%d", REAL_TO_INT( sound2DVolume * 100.0f ) );
    (*pref)["SFXVolume"] = prefString;
    prefString.format("%d", REAL_TO_INT( sound3DVolume * 100.0f ) );
		(*pref)["SFX3DVolume"] = prefString;
	}

	//-------------------------------------------------------------------------------------------------
	// slider Voice volume
	val = GadgetSliderGetPosition(sliderVoiceVolume);
	if(val != -1)
	{
    AsciiString prefString;
    prefString.format("%d", val);
    (*pref)["VoiceVolume"] = prefString;
    TheAudio->setVolume(val / 100.0f, (AudioAffect) (AudioAffect_Speech | AudioAffect_SystemSetting));
	}

	//-------------------------------------------------------------------------------------------------
	// Money tick volume
	// TheSuperHackers @todo Add options slider ?
	{
		val = pref->getMoneyTransactionVolume();
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["MoneyTransactionVolume"] = prefString;
		TheAudio->friend_getAudioSettings()->m_preferredMoneyTransactionVolume = val / 100.0f;
	}

	//-------------------------------------------------------------------------------------------------
	// Play audio in background
	{
		Bool enabled = pref->getPlayAudioInBackground();
		AsciiString prefString;
		prefString = enabled ? "yes" : "no";
		(*pref)["PlayAudioInBackground"] = prefString;
		TheAudio->friend_getAudioSettings()->m_playAudioInBackground = enabled;
	}

 	//-------------------------------------------------------------------------------------------------
 	// slider Gamma
 	val = GadgetSliderGetPosition(sliderGamma);
 	if(val != -1)
 	{
		Real gammaval=1.0f;
		//generate a value between 0.6 and 2.0.
		if (val < 50)
		{
			//darker gamma
			if (val <= 0)
				gammaval = 0.6f;
			else
				gammaval=1.0f-(0.4f) * (Real)(50-val)/50.0f;
		}
		else
		if (val > 50)
			gammaval=1.0f+(1.0f) * (Real)(val-50)/50.0f;

 		AsciiString prefString;
 		prefString.format("%d", val);
 		(*pref)["Gamma"] = prefString;

		if (TheGlobalData->m_displayGamma != gammaval)
		{	TheWritableGlobalData->m_displayGamma = gammaval;
			TheDisplay->setGamma(TheGlobalData->m_displayGamma,0.0f, 1.0f, FALSE);
		}
 	}

	//-------------------------------------------------------------------------------------------------
	// Set Network Latency Font Size
	val = pref->getNetworkLatencyFontSize();
	if (val >= 0)
	{
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["NetworkLatencyFontSize"] = prefString;
		TheInGameUI->refreshNetworkLatencyResources();
	}

	//-------------------------------------------------------------------------------------------------
	// Set Render FPS Font Size
	val = pref->getRenderFpsFontSize();
	if (val >= 0)
	{
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["RenderFpsFontSize"] = prefString;
		TheInGameUI->refreshRenderFpsResources();
	}

	//-------------------------------------------------------------------------------------------------
	// Set System Time Font Size
	val = pref->getSystemTimeFontSize(); // TheSuperHackers @todo replace with options input when applicable
	if (val >= 0)
	{
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["SystemTimeFontSize"] = prefString;
		TheInGameUI->refreshSystemTimeResources();
	}

	//-------------------------------------------------------------------------------------------------
	// Set Game Time Font Size
	val = pref->getGameTimeFontSize(); // TheSuperHackers @todo replace with options input when applicable
	if (val >= 0)
	{
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["GameTimeFontSize"] = prefString;
		TheInGameUI->refreshGameTimeResources();
	}

	//-------------------------------------------------------------------------------------------------
	// Set Player Info List Font Size
	val = pref->getPlayerInfoListFontSize();
	if (val >= 0)
	{
		AsciiString prefString;
		prefString.format("%d", val);
		(*pref)["PlayerInfoListFontSize"] = prefString;
		TheInGameUI->refreshPlayerInfoListResources();
	}

	//-------------------------------------------------------------------------------------------------
	// Set User Font Scaling Percentage
	val = pref->getResolutionFontAdjustment() * 100.0f; // TheSuperHackers @todo replace with options input when applicable
	if (val >= 0 || val == -100)
	{
		AsciiString prefString;
		prefString.format("%d", REAL_TO_INT( val ) );
		(*pref)["ResolutionFontAdjustment"] = prefString;
		TheGlobalLanguageData->m_userResolutionFontSizeAdjustment = (Real)val / 100.0f;
	}

	//-------------------------------------------------------------------------------------------------
	// Set Money Per Minute
	{
		Bool show = pref->getShowMoneyPerMinute();
		AsciiString prefString;
		prefString = show ? "yes" : "no";
		(*pref)["ShowMoneyPerMinute"] = prefString;
		TheWritableGlobalData->m_showMoneyPerMinute = show;
	}

	//-------------------------------------------------------------------------------------------------
	// Set Game Window Transition Speed Multiplier
	{
		Real speed = pref->getGameWindowTransitionSpeedMultiplier();
		AsciiString prefString;
		prefString.format("%g", speed);
		(*pref)["GameWindowTransitionSpeedMultiplier"] = prefString;
		TheWritableGlobalData->m_gameWindowTransitionSpeedMultiplier = speed;
	}

	//-------------------------------------------------------------------------------------------------
	// Set JPEG screenshot quality
	{
		Int quality = pref->getJpegQuality();
		AsciiString prefString;
		prefString.format("%d", quality);
		(*pref)["JpegQuality"] = prefString;
		TheWritableGlobalData->m_jpegQuality = quality;
	}

	//-------------------------------------------------------------------------------------------------
	// Remaster @feature Renderer. Only written to Options.ini; the renderer is picked at startup.
	if (buttonRenderer)
	{
		(*pref)["Renderer"] = rendererModern ? "DX11" : "DX8";
	}
	if (buttonTextures)
	{
		(*pref)["HDTextures"] = texturesHD ? "yes" : "no";
		if (TheDisplay && texturesHD != TheGlobalData->m_useHDTextures)
			TheDisplay->setUseHDTextures( texturesHD );	// switches straight away
	}
	if (buttonMovies)
	{
		(*pref)["HDMovies"] = moviesHD ? "yes" : "no";
		TheWritableGlobalData->m_useHDMovies = moviesHD;	// used by the next movie that opens
	}
	if (buttonInterface)
	{
		(*pref)["HDInterface"] = interfaceHD ? "yes" : "no";
		if (TheDisplay && interfaceHD != TheGlobalData->m_useHDInterface)
			TheDisplay->setUseHDInterface( interfaceHD );	// switches straight away
	}

	//-------------------------------------------------------------------------------------------------
	// Remaster @feature HudScaling. Read here, applied together with the resolution change below,
	// because rebuilding the layouts destroys this menu.
	Bool hudScalingChanged = FALSE;
	if (checkCenteredHud)
	{
		const Bool centered = GadgetCheckBoxIsChecked( checkCenteredHud );
		(*pref)["HudScaling"] = centered ? "Centered" : "Stretched";
		if (centered != TheGlobalData->m_hudScalingCentered)
		{
			TheWritableGlobalData->m_hudScalingCentered = centered;
			hudScalingChanged = TRUE;
		}
	}

	//-------------------------------------------------------------------------------------------------
	// Resolution
	//
	// TheSuperHackers @bugfix xezon 12/06/2025 Now performs the resolution change at the very end of
	// processing all the options. This is necessary, because recreating the Shell will destroy the
	// Options Menu and therefore prevent any further ui gadget interactions afterwards.

	GadgetComboBoxGetSelectedPos( comboBoxResolution, &index );
	Int xres, yres, bitDepth;

	oldDispSettings.xRes = TheDisplay->getWidth();
	oldDispSettings.yRes = TheDisplay->getHeight();
	oldDispSettings.bitDepth = TheDisplay->getBitDepth();
	oldDispSettings.windowed = TheDisplay->getWindowed();

	if (comboBoxResolution && comboBoxResolution->winGetEnabled() && index < TheDisplay->getDisplayModeCount() && index >= 0)
	{
		TheDisplay->getDisplayModeDescription(index,&xres,&yres,&bitDepth);
		if (TheGlobalData->m_xResolution != xres || TheGlobalData->m_yResolution != yres)
		{
			if (TheDisplay->setDisplayMode(xres,yres,bitDepth,TheDisplay->getWindowed()))
			{
				dispChanged = TRUE;
				TheWritableGlobalData->m_xResolution = xres;
				TheWritableGlobalData->m_yResolution = yres;

				TheHeaderTemplateManager->onResolutionChanged();
				TheMouse->onResolutionChanged();

				//Save new settings for a dialog box confirmation after options are accepted
				newDispSettings.xRes = xres;
				newDispSettings.yRes = yres;
				newDispSettings.bitDepth = bitDepth;
				newDispSettings.windowed = TheDisplay->getWindowed();

				AsciiString prefString;
				prefString.format("%d %d", xres, yres );
				(*pref)["Resolution"] = prefString;

				TheShell->recreateWindowLayouts();

				TheInGameUI->recreateControlBar();
				TheInGameUI->refreshCustomUiResources();
				hudScalingChanged = FALSE; // Remaster: already rebuilt
			}
		}
	}

	// Remaster @feature Rebuild the HUD and menus for the new HudScaling, like a resolution change does.
	if (hudScalingChanged)
	{
		TheHeaderTemplateManager->onResolutionChanged();
		// Rebuilding the shell screens during a match ends the match, so then only the HUD is rebuilt.
		// The menus pick up the new layout the next time they open.
		if (!TheGameLogic->isInGame() || TheGameLogic->isInShellGame())
			TheShell->recreateWindowLayouts();
		TheInGameUI->recreateControlBar();
		TheInGameUI->refreshCustomUiResources();

		// A new control bar starts empty and hidden; during a match, set it up for the player again.
		if (TheGameLogic->isInGame() && !TheGameLogic->isInShellGame())
		{
			Player *player = rts::getObservedOrLocalPlayer_Safe();
			if (player)
			{
				TheControlBar->setControlBarSchemeByPlayer(player);
				TheControlBar->initSpecialPowershortcutBar(player);
			}
			TheControlBar->markUIDirty();
			ShowControlBar(TRUE);
		}
	}

	// MUST NEVER ADD ANOTHER OPTION HERE AT THE END !
}

static void DestroyOptionsLayout() {

	SignalUIInteraction(SHELL_SCRIPT_HOOK_OPTIONS_CLOSED);

	TheShell->destroyOptionsLayout();
	OptionsLayout = nullptr;
}

static void showAdvancedOptions()
{
	WinAdvancedDisplay->winHide(FALSE);
}

static void acceptAdvancedOptions()
{
	WinAdvancedDisplay->winHide(TRUE);
}

static void cancelAdvancedOptions()
{
	//restore the detail selection back to initial state
	GadgetComboBoxSetSelectedPos(comboBoxDetail, (Int)TheGameLODManager->getStaticLODLevel());

	WinAdvancedDisplay->winHide(TRUE);
}

// TheSuperHackers @tweak Now prints additional version information in the version label.
static void initLabelVersion()
{
	NameKeyType versionID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:LabelVersion" );
	GameWindow *labelVersion = TheWindowManager->winGetWindowFromId( nullptr, versionID );

	if (labelVersion)
	{
		if (TheVersion && TheGlobalData)
		{
			UnicodeString text = TheVersion->getUnicodeProductVersionHashString();
			GadgetStaticTextSetText( labelVersion, text );
		}
		else
		{
			labelVersion->winHide( TRUE );
		}
	}
}

// Remaster @feature OptionsMenu.wnd ships in WindowZH.big, so the "Centered HUD" check box is made
// here. It copies the look of the Retaliation check box and sits to its right, under the
// double click attack move check box.
static void initCheckCenteredHud()
{
	checkCenteredHud = nullptr;
	GameWindow *source = checkRetaliation;
	GameWindow *column = checkDoubleClickAttackMove;
	if (source == nullptr || column == nullptr)
		return;

	GameWindow *parent = source->winGetParent();
	if (parent == nullptr || column->winGetParent() != parent)
		return;

	WinInstanceData *src = source->winGetInstanceData();
	WinInstanceData instData;
	instData.init();
	instData.m_style = src->m_style;
	for (Int i = 0; i < MAX_DRAW_DATA; ++i)
	{
		instData.m_enabledDrawData[i] = src->m_enabledDrawData[i];
		instData.m_disabledDrawData[i] = src->m_disabledDrawData[i];
		instData.m_hiliteDrawData[i] = src->m_hiliteDrawData[i];
	}
	instData.m_enabledText = src->m_enabledText;
	instData.m_disabledText = src->m_disabledText;
	instData.m_hiliteText = src->m_hiliteText;
	instData.m_imeCompositeText = src->m_imeCompositeText;
	instData.m_imageOffset = src->m_imageOffset;
	instData.m_font = src->m_font;
	instData.m_headerTemplateName = src->m_headerTemplateName;

	Int x, y, width, height, columnX, columnY;
	source->winGetPosition( &x, &y );
	source->winGetSize( &width, &height );
	column->winGetPosition( &columnX, &columnY );
	Int columnWidth, columnHeight;
	column->winGetSize( &columnWidth, &columnHeight );

	checkCenteredHud = TheWindowManager->gogoGadgetCheckbox( parent, source->winGetStatus(),
		columnX, y, columnWidth, height, &instData, src->m_font, FALSE );
	if (checkCenteredHud == nullptr)
		return;

	checkCenteredHud->winSetFont( source->winGetFont() );
	GadgetCheckBoxSetText( checkCenteredHud, L"Centered HUD (wide screens)" );
	checkCenteredHud->winSetTooltip( L"Keep the HUD and menus at their original 4:3 shape, centered on the screen." );
	GadgetCheckBoxSetChecked( checkCenteredHud, TheGlobalData->m_hudScalingCentered );
}

//-------------------------------------------------------------------------------------------------
// Remaster @feature Hotkeys panel. The game never shipped its keyboard options screen, so this one
// is made in code inside the Options menu, like the advanced display panel it borrows its look from.
// Changes are kept aside until Accept, which applies them and writes CommandMap.ini to the user
// data folder (only the keys that differ from the defaults).
//-------------------------------------------------------------------------------------------------
struct HotkeyRow
{
	Bool header;
	GameMessage::Type meta;
};

static GameWindow *hotkeysPanel = nullptr;
static GameWindow *hotkeysList = nullptr;
static GameWindow *hotkeysStatus = nullptr;
static GameWindow *hotkeysButtonClear = nullptr;
static GameWindow *hotkeysButtonReset = nullptr;
static GameWindow *hotkeysButtonAccept = nullptr;
static GameWindow *hotkeysButtonBack = nullptr;
static GameWindow *buttonHotkeys = nullptr;
static std::vector<MetaMap::Binding> hotkeysPending;
static std::vector<HotkeyRow> hotkeysRows;
static Int hotkeysCaptureRow = -1;
static Bool hotkeysIgnoreSelect = FALSE;

static const Int HOTKEYS_LAYOUT_WIDTH = 485;	// the advanced display panel at 800x600
static const Int HOTKEYS_LAYOUT_HEIGHT = 492;
static Int hotkeysPanelWidth = HOTKEYS_LAYOUT_WIDTH;
static Int hotkeysPanelHeight = HOTKEYS_LAYOUT_HEIGHT;

static Int hotkeysX( Int v ) { return v * hotkeysPanelWidth / HOTKEYS_LAYOUT_WIDTH; }
static Int hotkeysY( Int v ) { return v * hotkeysPanelHeight / HOTKEYS_LAYOUT_HEIGHT; }

static void copyWindowLook( WinInstanceData *dst, WinInstanceData *src )
{
	for (Int i = 0; i < MAX_DRAW_DATA; ++i)
	{
		dst->m_enabledDrawData[i] = src->m_enabledDrawData[i];
		dst->m_disabledDrawData[i] = src->m_disabledDrawData[i];
		dst->m_hiliteDrawData[i] = src->m_hiliteDrawData[i];
	}
	dst->m_enabledText = src->m_enabledText;
	dst->m_disabledText = src->m_disabledText;
	dst->m_hiliteText = src->m_hiliteText;
	dst->m_imeCompositeText = src->m_imeCompositeText;
	dst->m_imageOffset = src->m_imageOffset;
	dst->m_font = src->m_font;
	dst->m_headerTemplateName = src->m_headerTemplateName;
}

static void initInstanceDataFrom( WinInstanceData &instData, GameWindow *source, UnsignedInt status )
{
	instData.init();
	instData.m_style = source->winGetInstanceData()->m_style;
	instData.m_status = status;
	copyWindowLook( &instData, source->winGetInstanceData() );
}

/// Give a window made by the gadget code the look of a window loaded from OptionsMenu.wnd.
static void applyWindowLook( GameWindow *dst, GameWindow *src )
{
	if (dst == nullptr || src == nullptr)
		return;
	copyWindowLook( dst->winGetInstanceData(), src->winGetInstanceData() );
	dst->winSetDrawFunc( src->winGetDrawFunc() );
	dst->winSetFont( src->winGetFont() );
	applyWindowLook( dst->winGetChild(), src->winGetChild() );	// slider thumb
}

static UnsignedInt visibleStatus( GameWindow *source )
{
	return source->winGetStatus() & ~WIN_STATUS_HIDDEN;
}

static GameWindow *makeHotkeysButton( GameWindow *source, Int x, Int y, Int width, Int height, const wchar_t *text, GameWindow *parent = nullptr )
{
	WinInstanceData instData;
	initInstanceDataFrom( instData, source, visibleStatus( source ) );
	GameWindow *button = TheWindowManager->gogoGadgetPushButton( parent ? parent : hotkeysPanel, visibleStatus( source ),
		x, y, width, height, &instData, source->winGetFont(), FALSE );
	if (button)
	{
		button->winSetFont( source->winGetFont() );
		GadgetButtonSetText( button, text );
	}
	return button;
}

static GameWindow *makeHotkeysText( GameWindow *source, Int x, Int y, Int width, Int height, GameWindow *parent = nullptr )
{
	WinInstanceData instData;
	initInstanceDataFrom( instData, source, visibleStatus( source ) );
	TextData textData;
	memset( &textData, 0, sizeof(textData) );
	if (const TextData *srcText = (const TextData *)source->winGetUserData())
	{
		textData.centered = srcText->centered;
		textData.centeredVertically = srcText->centeredVertically;
		textData.leftMargin = srcText->leftMargin;
		textData.topMargin = srcText->topMargin;
	}
	GameWindow *text = TheWindowManager->gogoGadgetStaticText( parent ? parent : hotkeysPanel, visibleStatus( source ),
		x, y, width, height, &instData, &textData, source->winGetFont(), FALSE );
	if (text)
		text->winSetFont( source->winGetFont() );
	return text;
}

static Bool isHotkeyListed( const MetaMapRec *map )
{
	if (map->m_displayName.isEmpty())
		return FALSE;
	if ((map->m_usableIn & COMMANDUSABLE_GAME) == 0)
		return FALSE;
	if (map->m_category == CATEGORY_DEBUG)
		return FALSE;
	const char *name = MetaMap::getMetaTypeName( map->m_meta );
	if (name == nullptr || strncmp( name, "END_", 4 ) == 0)
		return FALSE;
	// Commands held on a bare modifier (force attack on Ctrl, waypoints on Alt...) stay as they are.
	MetaMap::Binding def;
	if (TheMetaMap->getDefaultBinding( map->m_meta, def ) && def.key == MK_NONE && def.modState != NONE)
		return FALSE;
	return TRUE;
}

static bool compareHotkeyRecs( const MetaMapRec *a, const MetaMapRec *b )
{
	if (a->m_category != b->m_category)
		return a->m_category < b->m_category;
	return a->m_meta < b->m_meta;
}

static const wchar_t *getHotkeyCategoryTitle( MappableKeyCategories category )
{
	switch (category)
	{
		case CATEGORY_CONTROL: return L"Control";
		case CATEGORY_INFORMATION: return L"Information";
		case CATEGORY_INTERFACE: return L"Interface";
		case CATEGORY_SELECTION: return L"Selection";
		case CATEGORY_TAUNT: return L"Taunts";
		case CATEGORY_TEAM: return L"Control groups";
		default: return L"Other";
	}
}

static MetaMap::Binding *findPendingBinding( GameMessage::Type meta )
{
	for (size_t i = 0; i < hotkeysPending.size(); ++i)
		if (hotkeysPending[i].meta == meta)
			return &hotkeysPending[i];
	return nullptr;
}

/// The END_ command that goes with a BEGIN_ command (camera rotate and zoom keys), if any.
static MetaMap::Binding *findPairedEndBinding( GameMessage::Type meta )
{
	const char *name = MetaMap::getMetaTypeName( meta );
	if (name == nullptr || strncmp( name, "BEGIN_", 6 ) != 0)
		return nullptr;
	AsciiString endName( "END_" );
	endName.concat( name + 6 );
	for (size_t i = 0; i < hotkeysPending.size(); ++i)
	{
		const char *other = MetaMap::getMetaTypeName( hotkeysPending[i].meta );
		if (other && strcmp( endName.str(), other ) == 0)
			return &hotkeysPending[i];
	}
	return nullptr;
}

static UnicodeString getHotkeyCommandName( GameMessage::Type meta )
{
	const MetaMapRec *map = TheMetaMap->findMetaMapRec( meta );
	if (map && !map->m_displayName.isEmpty() && !map->m_displayName.startsWith( L"MISSING:" ))
		return map->m_displayName;

	// No translated name (the stock game has none for bookmarks 5 to 8): make one from the INI name.
	UnicodeString name;
	const char *iniName = MetaMap::getMetaTypeName( meta );
	if (iniName == nullptr)
		return name;
	if (strncmp( iniName, "SAVE_VIEW", 9 ) == 0)
	{
		name.format( L"Set Bookmark %hs", iniName + 9 );
		return name;
	}
	if (strncmp( iniName, "VIEW_VIEW", 9 ) == 0)
	{
		name.format( L"View Bookmark %hs", iniName + 9 );
		return name;
	}
	AsciiString pretty;
	for (const char *c = iniName; *c; ++c)
	{
		char ch = (*c == '_') ? ' ' : *c;
		if (c != iniName && ch >= 'A' && ch <= 'Z')
			ch = ch - 'A' + 'a';
		pretty.concat( ch );
	}
	name.translate( pretty );
	return name;
}

static void unbindPending( MetaMap::Binding *binding )
{
	if (binding == nullptr)
		return;
	binding->key = MK_NONE;
	binding->modState = NONE;
	if (MetaMap::Binding *end = findPairedEndBinding( binding->meta ))
	{
		end->key = MK_NONE;
		end->modState = NONE;
	}
}

static void setHotkeysStatus( const UnicodeString &text )
{
	if (hotkeysStatus)
		GadgetStaticTextSetText( hotkeysStatus, text );
}

static void refreshHotkeyKeys()
{
	const Color keyColor = GameMakeColor( 160, 200, 255, 255 );
	const Color unboundColor = GameMakeColor( 128, 128, 128, 255 );
	const Color captureColor = GameMakeColor( 255, 220, 64, 255 );

	for (size_t row = 0; row < hotkeysRows.size(); ++row)
	{
		if (hotkeysRows[row].header)
			continue;
		if ((Int)row == hotkeysCaptureRow)
		{
			GadgetListBoxAddEntryText( hotkeysList, UnicodeString( L"Press a key..." ), captureColor, row, 1, TRUE );
			continue;
		}
		const MetaMap::Binding *binding = findPendingBinding( hotkeysRows[row].meta );
		UnicodeString text;
		if (binding)
			text = MetaMap::getBindingDisplayString( binding->key, binding->modState );
		if (text.isEmpty())
			GadgetListBoxAddEntryText( hotkeysList, UnicodeString( L"-" ), unboundColor, row, 1, TRUE );
		else
			GadgetListBoxAddEntryText( hotkeysList, text, keyColor, row, 1, TRUE );
	}
}

static void fillHotkeysList()
{
	const Color headerColor = GameMakeColor( 230, 200, 80, 255 );
	const Color nameColor = GameMakeColor( 255, 255, 255, 255 );

	hotkeysIgnoreSelect = TRUE;
	GadgetListBoxReset( hotkeysList );
	hotkeysRows.clear();

	std::vector<const MetaMapRec *> recs;
	for (const MetaMapRec *map = TheMetaMap->getFirstMetaMapRec(); map; map = map->m_next)
		if (isHotkeyListed( map ))
			recs.push_back( map );
	std::stable_sort( recs.begin(), recs.end(), compareHotkeyRecs );

	const Int maxRows = GadgetListBoxGetListLength( hotkeysList );
	Int lastCategory = -1;
	for (size_t i = 0; i < recs.size() && (Int)hotkeysRows.size() + 2 <= maxRows; ++i)
	{
		const MetaMapRec *map = recs[i];
		if ((Int)map->m_category != lastCategory)
		{
			lastCategory = map->m_category;
			Int row = GadgetListBoxAddEntryText( hotkeysList, UnicodeString( getHotkeyCategoryTitle( map->m_category ) ), headerColor, -1, 0 );
			GadgetListBoxAddEntryText( hotkeysList, UnicodeString::TheEmptyString, headerColor, row, 1 );
			HotkeyRow header = { TRUE, GameMessage::MSG_INVALID };
			hotkeysRows.push_back( header );
		}
		UnicodeString name( L"   " );
		name.concat( getHotkeyCommandName( map->m_meta ) );
		Int row = GadgetListBoxAddEntryText( hotkeysList, name, nameColor, -1, 0 );
		GadgetListBoxAddEntryText( hotkeysList, UnicodeString::TheEmptyString, nameColor, row, 1 );
		HotkeyRow entry = { FALSE, map->m_meta };
		hotkeysRows.push_back( entry );
	}

	refreshHotkeyKeys();
	hotkeysIgnoreSelect = FALSE;
}

static const UnicodeString &getHotkeysHelpText()
{
	static UnicodeString help( L"Click a command, then press its new key. Esc cancels." );
	return help;
}

static void cancelHotkeyCapture()
{
	if (hotkeysCaptureRow < 0)
		return;
	hotkeysCaptureRow = -1;
	refreshHotkeyKeys();
	setHotkeysStatus( getHotkeysHelpText() );
}

static void beginHotkeyCapture( Int row )
{
	if (row < 0 || row >= (Int)hotkeysRows.size() || hotkeysRows[row].header)
	{
		cancelHotkeyCapture();
		return;
	}
	hotkeysCaptureRow = row;
	refreshHotkeyKeys();
	UnicodeString text;
	text.format( L"Press the new key for %ls. Esc cancels.", getHotkeyCommandName( hotkeysRows[row].meta ).str() );
	setHotkeysStatus( text );
	TheWindowManager->winSetFocus( hotkeysPanel );
}

static Bool usableInOverlaps( GameMessage::Type a, GameMessage::Type b )
{
	const MetaMapRec *mapA = TheMetaMap->findMetaMapRec( a );
	const MetaMapRec *mapB = TheMetaMap->findMetaMapRec( b );
	if (mapA == nullptr || mapB == nullptr)
		return TRUE;
	return (mapA->m_usableIn & mapB->m_usableIn) != 0;
}

/// Unbind every other command on the same key, modifiers and transition. Returns the first one's name.
static void unbindHotkeyConflicts( const MetaMap::Binding &binding, const MetaMap::Binding *keep, UnicodeString &firstConflict )
{
	for (size_t i = 0; i < hotkeysPending.size(); ++i)
	{
		MetaMap::Binding &other = hotkeysPending[i];
		if (&other == keep || other.meta == binding.meta)
			continue;
		if (other.key != binding.key || other.modState != binding.modState || other.transition != binding.transition)
			continue;
		if (!usableInOverlaps( other.meta, binding.meta ))
			continue;
		if (firstConflict.isEmpty())
			firstConflict = getHotkeyCommandName( other.meta );
		unbindPending( &other );
	}
}

static void assignCapturedHotkey( MappableKeyType key, MappableKeyModState modState )
{
	const Int row = hotkeysCaptureRow;
	hotkeysCaptureRow = -1;
	MetaMap::Binding *binding = (row >= 0 && row < (Int)hotkeysRows.size()) ? findPendingBinding( hotkeysRows[row].meta ) : nullptr;
	if (binding == nullptr)
	{
		refreshHotkeyKeys();
		return;
	}

	binding->key = key;
	binding->modState = modState;
	MetaMap::Binding *end = findPairedEndBinding( binding->meta );
	if (end)
	{
		end->key = key;
		end->modState = modState;
	}

	UnicodeString conflict;
	unbindHotkeyConflicts( *binding, end, conflict );
	if (end)
		unbindHotkeyConflicts( *end, binding, conflict );

	refreshHotkeyKeys();

	UnicodeString keyText = MetaMap::getBindingDisplayString( key, modState );
	UnicodeString text;
	if (conflict.isEmpty())
		text.format( L"%ls is now on %ls.", getHotkeyCommandName( binding->meta ).str(), keyText.str() );
	else
		text.format( L"%ls: %ls. %ls is now unbound.", getHotkeyCommandName( binding->meta ).str(), keyText.str(), conflict.str() );
	setHotkeysStatus( text );
}

static Bool isKnownMappableKey( Int key )
{
	for (const LookupListRec *rec = KeyNames; rec->name; ++rec)
		if (rec->value == key)
			return key != MK_NONE;
	return FALSE;
}

static void closeHotkeysPanel()
{
	hotkeysCaptureRow = -1;
	if (hotkeysPanel == nullptr)
		return;
	TheWindowManager->winUnsetModal( hotkeysPanel );
	hotkeysPanel->winHide( TRUE );
	TheWindowManager->winSetFocus( hotkeysPanel->winGetParent() );
}

static void showHotkeysPanel()
{
	if (hotkeysPanel == nullptr || TheMetaMap == nullptr)
		return;

	hotkeysPending.clear();
	for (const MetaMapRec *map = TheMetaMap->getFirstMetaMapRec(); map; map = map->m_next)
	{
		MetaMap::Binding binding;
		binding.meta = map->m_meta;
		binding.key = map->m_key;
		binding.transition = map->m_transition;
		binding.modState = map->m_modState;
		hotkeysPending.push_back( binding );
	}

	hotkeysCaptureRow = -1;
	fillHotkeysList();
	setHotkeysStatus( getHotkeysHelpText() );

	hotkeysPanel->winHide( FALSE );
	hotkeysPanel->winBringToTop();
	TheWindowManager->winSetModal( hotkeysPanel );
	TheWindowManager->winSetFocus( hotkeysPanel );
}

static void acceptHotkeys()
{
	for (size_t i = 0; i < hotkeysPending.size(); ++i)
	{
		MetaMapRec *map = TheMetaMap->findMetaMapRec( hotkeysPending[i].meta );
		if (map == nullptr)
			continue;
		map->m_key = hotkeysPending[i].key;
		map->m_modState = hotkeysPending[i].modState;
		map->m_transition = hotkeysPending[i].transition;
	}

	if (!TheMetaMap->saveUserBindings())
	{
		UnicodeString text;
		UnicodeString path;
		path.translate( MetaMap::getUserBindingsPath() );
		text.format( L"The keys work now, but could not be saved to %ls.", path.str() );
		setHotkeysStatus( text );
		return;
	}
	closeHotkeysPanel();
}

static WindowMsgHandledType HotkeysPanelInput( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	if (msg != GWM_CHAR)
		return MSG_IGNORED;

	const Int key = (Int)mData1;
	const UnsignedInt state = (UnsignedInt)mData2;
	const Bool isModifierKey = key == KEY_LCTRL || key == KEY_RCTRL || key == KEY_LSHIFT || key == KEY_RSHIFT
		|| key == KEY_LALT || key == KEY_RALT;

	if (hotkeysCaptureRow >= 0)
	{
		if (key == KEY_ESC)
		{
			if (BitIsSet( state, KEY_STATE_UP ))
				cancelHotkeyCapture();
		}
		else if (!isModifierKey && BitIsSet( state, KEY_STATE_DOWN ))
		{
			if (!isKnownMappableKey( key ))
			{
				setHotkeysStatus( UnicodeString( L"That key can't be used. Press another key, or Esc to cancel." ) );
			}
			else
			{
				Int modState = NONE;
				if (state & KEY_STATE_CONTROL)
					modState |= CTRL;
				if (state & (KEY_STATE_LSHIFT | KEY_STATE_RSHIFT))
					modState |= SHIFT;
				if (state & KEY_STATE_ALT)
					modState |= ALT;
				assignCapturedHotkey( (MappableKeyType)key, (MappableKeyModState)modState );
			}
		}
		return MSG_HANDLED;
	}

	if (key == KEY_ESC && BitIsSet( state, KEY_STATE_UP ))
		closeHotkeysPanel();

	// Keep every key away from the Options menu behind this panel.
	return MSG_HANDLED;
}

static WindowMsgHandledType HotkeysPanelSystem( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	switch (msg)
	{
		case GWM_INPUT_FOCUS:
			if (mData1 == TRUE)
				*(Bool *)mData2 = TRUE;
			return MSG_HANDLED;

		case GLM_SELECTED:
			if (!hotkeysIgnoreSelect && (GameWindow *)mData1 == hotkeysList)
				beginHotkeyCapture( (Int)mData2 );
			return MSG_HANDLED;

		case GBM_SELECTED:
		{
			GameWindow *control = (GameWindow *)mData1;
			if (control == hotkeysButtonBack)
			{
				closeHotkeysPanel();
			}
			else if (control == hotkeysButtonAccept)
			{
				acceptHotkeys();
			}
			else if (control == hotkeysButtonReset)
			{
				hotkeysCaptureRow = -1;
				for (size_t i = 0; i < hotkeysPending.size(); ++i)
				{
					MetaMap::Binding def;
					if (TheMetaMap->getDefaultBinding( hotkeysPending[i].meta, def ))
						hotkeysPending[i] = def;
				}
				refreshHotkeyKeys();
				setHotkeysStatus( UnicodeString( L"Back to the game's default keys. Accept keeps this." ) );
			}
			else if (control == hotkeysButtonClear)
			{
				Int row = -1;
				GadgetListBoxGetSelected( hotkeysList, &row );
				hotkeysCaptureRow = -1;
				if (row >= 0 && row < (Int)hotkeysRows.size() && !hotkeysRows[row].header)
				{
					unbindPending( findPendingBinding( hotkeysRows[row].meta ) );
					UnicodeString text;
					text.format( L"%ls is now unbound.", getHotkeyCommandName( hotkeysRows[row].meta ).str() );
					setHotkeysStatus( text );
				}
				else
				{
					setHotkeysStatus( UnicodeString( L"Click a command first, then Clear unbinds it." ) );
				}
				refreshHotkeyKeys();
			}
			TheWindowManager->winSetFocus( hotkeysPanel );
			return MSG_HANDLED;
		}
	}
	return MSG_IGNORED;
}

/// Find the advanced panel's title: a direct child static text, centered if there is one.
static GameWindow *findPanelTitle( GameWindow *parent )
{
	GameWindow *anyText = nullptr;
	for (GameWindow *child = parent ? parent->winGetChild() : nullptr; child; child = child->winGetNext())
	{
		if (!BitIsSet( child->winGetStyle(), GWS_STATIC_TEXT ))
			continue;
		if (BitIsSet( child->winGetStatus(), WIN_STATUS_WRAP_CENTERED ))
			return child;
		if (anyText == nullptr)
			anyText = child;
	}
	return anyText;
}

static void placeHotkeysButton()
{
	// The unused ButtonKeyboardOptions sits off the menu; it goes at the right end of the
	// "Control Options" heading, above the double click check box.
	buttonHotkeys = TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonKeyboardOptions" ) );
	GameWindow *anchor = checkDoubleClickAttackMove;
	if (buttonHotkeys == nullptr || anchor == nullptr || hotkeysPanel == nullptr)
	{
		if (buttonHotkeys)
			buttonHotkeys->winHide( TRUE );
		return;
	}

	Int anchorX, anchorY, anchorW, anchorH, parentX, parentY;
	anchor->winGetScreenPosition( &anchorX, &anchorY );
	anchor->winGetSize( &anchorW, &anchorH );
	buttonHotkeys->winGetParent()->winGetScreenPosition( &parentX, &parentY );

	// At 800x600 the check box is 246x24 at y 302 and the heading row runs from y 273 to 297.
	const Int width = 150 * anchorW / 246;
	const Int height = anchorH;
	const Int y = anchorY - 28 * anchorH / 24;
	buttonHotkeys->winSetPosition( anchorX + anchorW - width - parentX, y - parentY );
	buttonHotkeys->winSetSize( width, height );
	if (ButtonAdvancedAccept)
		buttonHotkeys->winSetFont( ButtonAdvancedAccept->winGetFont() );
	GadgetButtonSetText( buttonHotkeys, UnicodeString( L"Hotkeys..." ) );
	buttonHotkeys->winSetTooltip( UnicodeString( L"Change the keys for commands and control groups." ) );
	buttonHotkeys->winHide( FALSE );
	buttonHotkeys->winBringToTop();
}

static void initHotkeysPanel()
{
	hotkeysPanel = nullptr;
	hotkeysList = nullptr;
	hotkeysStatus = nullptr;
	hotkeysButtonClear = hotkeysButtonReset = hotkeysButtonAccept = hotkeysButtonBack = nullptr;
	hotkeysRows.clear();
	hotkeysPending.clear();
	hotkeysCaptureRow = -1;

	GameWindow *sourcePanel = WinAdvancedDisplay;
	GameWindow *sourceButton = ButtonAdvancedAccept;
	GameWindow *sourceTitle = findPanelTitle( sourcePanel );
	ComboBoxData *comboData = comboBoxResolution ? (ComboBoxData *)comboBoxResolution->winGetUserData() : nullptr;
	GameWindow *sourceList = comboData ? comboData->listBox : nullptr;
	if (sourcePanel == nullptr || sourceButton == nullptr || sourceTitle == nullptr || sourceList == nullptr || TheMetaMap == nullptr)
	{
		placeHotkeysButton();
		return;
	}

	Int panelX, panelY;
	sourcePanel->winGetPosition( &panelX, &panelY );
	sourcePanel->winGetSize( &hotkeysPanelWidth, &hotkeysPanelHeight );

	WinInstanceData panelData;
	initInstanceDataFrom( panelData, sourcePanel, visibleStatus( sourcePanel ) | WIN_STATUS_HIDDEN );
	hotkeysPanel = TheWindowManager->winCreate( sourcePanel->winGetParent(), visibleStatus( sourcePanel ) | WIN_STATUS_HIDDEN,
		panelX, panelY, hotkeysPanelWidth, hotkeysPanelHeight, HotkeysPanelSystem, &panelData );
	if (hotkeysPanel == nullptr)
	{
		placeHotkeysButton();
		return;
	}
	hotkeysPanel->winSetDrawFunc( sourcePanel->winGetDrawFunc() );
	hotkeysPanel->winSetInputFunc( HotkeysPanelInput );

	// Title and the line under it.
	GameWindow *title = makeHotkeysText( sourceTitle, hotkeysX( 11 ), hotkeysY( 6 ), hotkeysX( 463 ), hotkeysY( 28 ) );
	if (title)
		GadgetStaticTextSetText( title, UnicodeString( L"Hotkeys" ) );
	GameWindow *sourceLine = TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:AdvanceOptionsLine" ) );
	if (sourceLine)
	{
		WinInstanceData lineData;
		initInstanceDataFrom( lineData, sourceLine, visibleStatus( sourceLine ) );
		Int lineW, lineH;
		sourceLine->winGetSize( &lineW, &lineH );
		GameWindow *line = TheWindowManager->winCreate( hotkeysPanel, visibleStatus( sourceLine ),
			0, hotkeysY( 37 ), hotkeysPanelWidth, lineH > 0 ? lineH : 1, nullptr, &lineData );
		if (line)
			line->winSetDrawFunc( sourceLine->winGetDrawFunc() );
	}

	// The command list: name and key columns, with the look of the resolution drop down list.
	{
		const UnsignedInt status = WIN_STATUS_ENABLED | (sourceList->winGetStatus() & WIN_STATUS_IMAGE);
		WinInstanceData listData;
		initInstanceDataFrom( listData, sourceList, status );
		ListboxData listbox;
		memset( &listbox, 0, sizeof(listbox) );
		listbox.listLength = 400;
		listbox.columns = 2;
		listbox.columnWidthPercentage = NEW Int[2];	// freed by the list box
		listbox.columnWidthPercentage[0] = 64;
		listbox.columnWidthPercentage[1] = 36;
		listbox.scrollBar = TRUE;
		listbox.forceSelect = TRUE;
		listbox.audioFeedback = TRUE;
		hotkeysList = TheWindowManager->gogoGadgetListBox( hotkeysPanel, status,
			hotkeysX( 12 ), hotkeysY( 46 ), hotkeysX( 461 ), hotkeysY( 374 ), &listData, &listbox, sourceList->winGetFont(), FALSE );
		if (hotkeysList)
		{
			hotkeysList->winSetFont( sourceList->winGetFont() );
			const ListboxData *srcParts = (const ListboxData *)sourceList->winGetUserData();
			ListboxData *parts = (ListboxData *)hotkeysList->winGetUserData();
			if (srcParts && parts)
			{
				applyWindowLook( parts->upButton, srcParts->upButton );
				applyWindowLook( parts->downButton, srcParts->downButton );
				applyWindowLook( parts->slider, srcParts->slider );
			}
		}
	}

	hotkeysStatus = makeHotkeysText( sourceTitle, hotkeysX( 12 ), hotkeysY( 424 ), hotkeysX( 461 ), hotkeysY( 26 ) );

	const Int buttonY = hotkeysY( 453 );
	const Int buttonW = hotkeysX( 112 );
	const Int buttonH = hotkeysY( 32 );
	hotkeysButtonClear = makeHotkeysButton( sourceButton, hotkeysX( 8 ), buttonY, buttonW, buttonH, L"Clear" );
	hotkeysButtonReset = makeHotkeysButton( sourceButton, hotkeysX( 124 ), buttonY, buttonW, buttonH, L"Reset All" );
	hotkeysButtonAccept = makeHotkeysButton( sourceButton, hotkeysX( 248 ), buttonY, buttonW, buttonH, L"Accept" );
	hotkeysButtonBack = makeHotkeysButton( sourceButton, hotkeysX( 364 ), buttonY, buttonW, buttonH, L"Back" );

	if (hotkeysList == nullptr || hotkeysButtonAccept == nullptr || hotkeysButtonBack == nullptr)
	{
		TheWindowManager->winDestroy( hotkeysPanel );
		hotkeysPanel = nullptr;
		hotkeysList = nullptr;
	}

	placeHotkeysButton();
}

//-------------------------------------------------------------------------------------------------
// Remaster @feature Renderer selector. A "Renderer" label and a DX11/DX8 button made in code to the
// right of the resolution box (OptionsMenu.wnd ships in WindowZH.big). The choice is written to
// Options.ini as Renderer and applies the next time the game starts.
//-------------------------------------------------------------------------------------------------
static void updateRendererButton()
{
	if (buttonRenderer)
		GadgetButtonSetText( buttonRenderer, UnicodeString( rendererModern ? L"DX11" : L"DX8" ) );
}

/// The static text right above a control, such as the "Resolution" label of its combo box.
static GameWindow *findLabelAbove( GameWindow *control )
{
	Int x, y, w, h;
	control->winGetPosition( &x, &y );
	control->winGetSize( &w, &h );
	GameWindow *best = nullptr;
	Int bestY = -100000;
	for (GameWindow *child = control->winGetParent()->winGetChild(); child; child = child->winGetNext())
	{
		if (child == control || !BitIsSet( child->winGetStyle(), GWS_STATIC_TEXT ))
			continue;
		Int cx, cy, cw, ch;
		child->winGetPosition( &cx, &cy );
		child->winGetSize( &cw, &ch );
		if (cy + ch > y + h / 2 || cy < y - 3 * h || abs( cx - x ) > w / 2)
			continue;
		if (cy > bestY)
		{
			bestY = cy;
			best = child;
		}
	}
	return best;
}

/// A button with a label above it, made right of a combo box (the resolution or detail box).
static GameWindow *makeComboSideButton( GameWindow *combo, const wchar_t *labelText, const wchar_t *tooltip )
{
	GameWindow *sourceButton = ButtonAdvancedAccept;
	GameWindow *bound = sliderGamma;
	if (combo == nullptr || sourceButton == nullptr || bound == nullptr || combo->winGetParent() == nullptr)
		return nullptr;
	GameWindow *parent = combo->winGetParent();

	Int comboX, comboY, comboW, comboH, boundX, boundY, boundW, boundH, parentX, parentY;
	combo->winGetScreenPosition( &comboX, &comboY );
	combo->winGetSize( &comboW, &comboH );
	bound->winGetScreenPosition( &boundX, &boundY );
	bound->winGetSize( &boundW, &boundH );
	parent->winGetScreenPosition( &parentX, &parentY );

	// At 800x600 the resolution box ends at x 319 and the brightness slider at x 374.
	const Int gap = comboH / 3;
	const Int x = comboX + comboW + gap;
	const Int width = boundX + boundW - x;
	if (width < comboH * 2)
		return nullptr;

	WinInstanceData instData;
	initInstanceDataFrom( instData, sourceButton, visibleStatus( sourceButton ) );
	GameWindow *button = TheWindowManager->gogoGadgetPushButton( parent, visibleStatus( sourceButton ),
		x - parentX, comboY - parentY, width, comboH, &instData, sourceButton->winGetFont(), FALSE );
	if (button == nullptr)
		return nullptr;
	button->winSetFont( sourceButton->winGetFont() );
	button->winSetTooltip( UnicodeString( tooltip ) );

	if (GameWindow *sourceLabel = findLabelAbove( combo ))
	{
		Int labelX, labelY, labelW, labelH;
		sourceLabel->winGetScreenPosition( &labelX, &labelY );
		sourceLabel->winGetSize( &labelW, &labelH );
		WinInstanceData labelData;
		initInstanceDataFrom( labelData, sourceLabel, visibleStatus( sourceLabel ) );
		TextData textData;
		memset( &textData, 0, sizeof(textData) );
		if (const TextData *srcText = (const TextData *)sourceLabel->winGetUserData())
		{
			textData.centered = srcText->centered;
			textData.centeredVertically = srcText->centeredVertically;
			textData.leftMargin = srcText->leftMargin;
			textData.topMargin = srcText->topMargin;
		}
		GameWindow *label = TheWindowManager->gogoGadgetStaticText( parent, visibleStatus( sourceLabel ),
			x - parentX, labelY - parentY, width + 2 * comboH, labelH, &labelData, &textData, sourceLabel->winGetFont(), FALSE );
		if (label)
		{
			label->winSetFont( sourceLabel->winGetFont() );
			GadgetStaticTextSetText( label, UnicodeString( labelText ) );
		}
	}
	return button;
}

static void initRendererButton()
{
	rendererModern = pref ? pref->getUseModernRenderer() : TRUE;
	buttonRenderer = makeComboSideButton( comboBoxResolution, L"Renderer",
		L"Graphics renderer. DX11 is the modern renderer, DX8 the original one. Applies the next time the game starts." );
	updateRendererButton();
}

//-------------------------------------------------------------------------------------------------
// Remaster @feature Wider Options window. OptionsMenu.wnd (in WindowZH.big) is laid out for 4:3 and
// the remaster adds buttons beside its boxes, so the window is stretched sideways around its center
// before anything else is placed. Fonts keep their size, so every label gets more room.
//-------------------------------------------------------------------------------------------------
static const Real OPTIONS_WIDEN_FACTOR = 1.3f;

static void widenChildren( GameWindow *window, Real factor )
{
	for (GameWindow *child = window->winGetChild(); child; child = child->winGetNext())
	{
		Int x, y, w, h;
		child->winGetPosition( &x, &y );
		child->winGetSize( &w, &h );
		child->winSetPosition( REAL_TO_INT( x * factor ), y );
		child->winSetSize( REAL_TO_INT( w * factor ), h );	// combo and list boxes lay out their parts on resize

		const UnsignedInt style = child->winGetStyle();
		if (BitIsSet( style, GWS_HORZ_SLIDER ))
		{
			// The tick spacing is worked out from the width when the range is set.
			Int minVal = 0, maxVal = 0;
			GadgetSliderGetMinMax( child, &minVal, &maxVal );
			if (maxVal > minVal)
				TheWindowManager->winSendSystemMsg( child, GSM_SET_MIN_MAX, minVal, maxVal );
		}
		else if ((style & GWS_GADGET_WINDOW) == 0)
		{
			widenChildren( child, factor );
		}
	}
}

static void widenOptionsMenu()
{
	if (comboBoxResolution == nullptr || TheDisplay == nullptr)
		return;

	// The options box is the outermost window above the resolution box that is not screen wide.
	const Int screenWidth = TheDisplay->getWidth();
	GameWindow *box = nullptr;
	for (GameWindow *window = comboBoxResolution->winGetParent(); window; window = window->winGetParent())
	{
		Int w, h;
		window->winGetSize( &w, &h );
		if (w >= screenWidth * 9 / 10)
			break;
		box = window;
	}
	if (box == nullptr)
		return;

	Int x, y, w, h;
	box->winGetPosition( &x, &y );
	box->winGetSize( &w, &h );
	const Int newWidth = REAL_TO_INT( w * OPTIONS_WIDEN_FACTOR );
	if (newWidth >= screenWidth)
		return;
	box->winSetPosition( x - (newWidth - w) / 2, y );
	box->winSetSize( newWidth, h );
	widenChildren( box, OPTIONS_WIDEN_FACTOR );
}

//-------------------------------------------------------------------------------------------------
// Remaster @feature HD Content page. One "HD Content" button right of the detail box opens a page,
// made in code with the look of the advanced display panel, that holds every HD/Original switch:
// textures (Options.ini HDTextures, applied straight away) and cutscenes (HDMovies, used by the next
// cutscene that plays). The choices are saved with the rest of the options when Accept is pressed.
// New HD switches get a row here.
//-------------------------------------------------------------------------------------------------
static GameWindow *hdPanel = nullptr;
static GameWindow *hdButtonDone = nullptr;
static GameWindow *buttonHDContent = nullptr;	// on the Options menu, opens the page
static GameWindow *hdTexturesNote = nullptr;
static GameWindow *hdMoviesNote = nullptr;
static GameWindow *hdInterfaceNote = nullptr;
static Int hdPanelWidth = HOTKEYS_LAYOUT_WIDTH;
static Int hdPanelHeight = HOTKEYS_LAYOUT_HEIGHT;

static Int hdX( Int v ) { return v * hdPanelWidth / HOTKEYS_LAYOUT_WIDTH; }
static Int hdY( Int v ) { return v * hdPanelHeight / HOTKEYS_LAYOUT_HEIGHT; }

static Bool isHDFolderInstalled( const char *folder )
{
	const DWORD attributes = GetFileAttributesA( folder );
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static void updateHDNote( GameWindow *note, Bool hd, const char *folder, const wchar_t *what )
{
	if (note == nullptr)
		return;
	UnicodeString text;
	if (!isHDFolderInstalled( folder ))
		text.format( L"The HD %ls are not installed, so the originals are used.", what );
	else if (hd)
		text.format( L"Using the HD %ls.", what );
	else
		text.format( L"Using the game's original %ls.", what );
	GadgetStaticTextSetText( note, text );
}

static void updateHDContentButton()
{
	if (buttonHDContent)
	{
		const wchar_t *summary = (texturesHD && moviesHD && interfaceHD) ? L"HD" : (!texturesHD && !moviesHD && !interfaceHD) ? L"Original" : L"Mixed";
		GadgetButtonSetText( buttonHDContent, UnicodeString( summary ) );
	}
}

static void updateTexturesButton()
{
	if (buttonTextures)
		GadgetButtonSetText( buttonTextures, UnicodeString( texturesHD ? L"HD" : L"Original" ) );
	updateHDNote( hdTexturesNote, texturesHD, "HDTextures", L"textures" );
	updateHDContentButton();
}

static void updateMoviesButton()
{
	if (buttonMovies)
		GadgetButtonSetText( buttonMovies, UnicodeString( moviesHD ? L"HD" : L"Original" ) );
	updateHDNote( hdMoviesNote, moviesHD, "HDMovies", L"cutscenes" );
	updateHDContentButton();
}

static void updateInterfaceButton()
{
	if (buttonInterface)
		GadgetButtonSetText( buttonInterface, UnicodeString( interfaceHD ? L"HD" : L"Original" ) );
	if (hdInterfaceNote)
	{
		const wchar_t *text = !interfaceHD ? L"Using the game's original control bar art and minimap."
			: isHDFolderInstalled( "HDInterface" ) ? L"Using the HD control bar art and the sharper minimap."
			: L"Sharper minimap. The HD control bar art is not installed.";
		GadgetStaticTextSetText( hdInterfaceNote, UnicodeString( text ) );
	}
	updateHDContentButton();
}

static void closeHDPanel()
{
	if (hdPanel == nullptr)
		return;
	TheWindowManager->winUnsetModal( hdPanel );
	hdPanel->winHide( TRUE );
	TheWindowManager->winSetFocus( hdPanel->winGetParent() );
}

static void showHDPanel()
{
	if (hdPanel == nullptr)
		return;
	updateInterfaceButton();
	updateTexturesButton();
	updateMoviesButton();
	hdPanel->winHide( FALSE );
	hdPanel->winBringToTop();
	TheWindowManager->winSetModal( hdPanel );
	TheWindowManager->winSetFocus( hdPanel );
}

static WindowMsgHandledType HDPanelInput( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	if (msg == GWM_CHAR && (UnsignedByte)mData1 == KEY_ESC && BitIsSet( mData2, KEY_STATE_UP ))
	{
		closeHDPanel();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

static WindowMsgHandledType HDPanelSystem( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	switch (msg)
	{
		case GWM_INPUT_FOCUS:
			if (mData1 == TRUE)
				*(Bool *)mData2 = TRUE;
			return MSG_HANDLED;

		case GBM_SELECTED:
		{
			GameWindow *control = (GameWindow *)mData1;
			if (control == hdButtonDone)
			{
				closeHDPanel();
				return MSG_HANDLED;
			}
			if (control == buttonTextures)
			{
				texturesHD = !texturesHD;
				updateTexturesButton();
			}
			else if (control == buttonMovies)
			{
				moviesHD = !moviesHD;
				updateMoviesButton();
			}
			else if (control == buttonInterface)
			{
				interfaceHD = !interfaceHD;
				updateInterfaceButton();
			}
			TheWindowManager->winSetFocus( hdPanel );
			return MSG_HANDLED;
		}
	}
	return MSG_IGNORED;
}

/// One row of the page: a name on the left, an HD/Original button on the right, a note under them.
static GameWindow *makeHDRow( GameWindow *sourceLabel, GameWindow *sourceButton, Int y, const wchar_t *name,
	const wchar_t *tooltip, GameWindow **note )
{
	if (GameWindow *label = makeHotkeysText( sourceLabel, hdX( 20 ), hdY( y ), hdX( 280 ), hdY( 30 ), hdPanel ))
		GadgetStaticTextSetText( label, UnicodeString( name ) );
	GameWindow *button = makeHotkeysButton( sourceButton, hdX( 313 ), hdY( y ), hdX( 152 ), hdY( 30 ), L"HD", hdPanel );
	if (button)
		button->winSetTooltip( UnicodeString( tooltip ) );
	*note = makeHotkeysText( sourceLabel, hdX( 20 ), hdY( y + 34 ), hdX( 445 ), hdY( 26 ), hdPanel );
	return button;
}

static void initHDContentPanel()
{
	hdPanel = hdButtonDone = buttonHDContent = hdTexturesNote = hdMoviesNote = hdInterfaceNote = nullptr;
	buttonTextures = buttonMovies = buttonInterface = nullptr;
	interfaceHD = TheGlobalData->m_useHDInterface;
	texturesHD = TheGlobalData->m_useHDTextures;
	moviesHD = TheGlobalData->m_useHDMovies;

	GameWindow *sourcePanel = WinAdvancedDisplay;
	GameWindow *sourceButton = ButtonAdvancedAccept;
	GameWindow *sourceTitle = findPanelTitle( sourcePanel );
	GameWindow *sourceLabel = comboBoxDetail ? findLabelAbove( comboBoxDetail ) : nullptr;
	if (sourceLabel == nullptr)
		sourceLabel = sourceTitle;
	if (sourcePanel == nullptr || sourceButton == nullptr || sourceTitle == nullptr)
		return;

	Int panelX, panelY;
	sourcePanel->winGetPosition( &panelX, &panelY );
	sourcePanel->winGetSize( &hdPanelWidth, &hdPanelHeight );

	WinInstanceData panelData;
	initInstanceDataFrom( panelData, sourcePanel, visibleStatus( sourcePanel ) | WIN_STATUS_HIDDEN );
	hdPanel = TheWindowManager->winCreate( sourcePanel->winGetParent(), visibleStatus( sourcePanel ) | WIN_STATUS_HIDDEN,
		panelX, panelY, hdPanelWidth, hdPanelHeight, HDPanelSystem, &panelData );
	if (hdPanel == nullptr)
		return;
	hdPanel->winSetDrawFunc( sourcePanel->winGetDrawFunc() );
	hdPanel->winSetInputFunc( HDPanelInput );

	if (GameWindow *title = makeHotkeysText( sourceTitle, hdX( 11 ), hdY( 6 ), hdX( 463 ), hdY( 28 ), hdPanel ))
		GadgetStaticTextSetText( title, UnicodeString( L"HD Content" ) );
	if (GameWindow *sourceLine = TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:AdvanceOptionsLine" ) ))
	{
		WinInstanceData lineData;
		initInstanceDataFrom( lineData, sourceLine, visibleStatus( sourceLine ) );
		Int lineW, lineH;
		sourceLine->winGetSize( &lineW, &lineH );
		if (GameWindow *line = TheWindowManager->winCreate( hdPanel, visibleStatus( sourceLine ),
			0, hdY( 37 ), hdPanelWidth, lineH > 0 ? lineH : 1, nullptr, &lineData ))
			line->winSetDrawFunc( sourceLine->winGetDrawFunc() );
	}

	buttonTextures = makeHDRow( sourceLabel, sourceButton, 56, L"Textures",
		L"HD uses the HD texture pack, Original the game's own textures. Ctrl+Shift+H switches while playing.", &hdTexturesNote );
	buttonMovies = makeHDRow( sourceLabel, sourceButton, 126, L"Cutscenes",
		L"HD plays the upscaled campaign cutscenes, Original the game's own.", &hdMoviesNote );
	buttonInterface = makeHDRow( sourceLabel, sourceButton, 196, L"Interface",
		L"HD uses the upscaled control bar art and draws a sharper minimap, Original the game's own.", &hdInterfaceNote );

	if (GameWindow *hint = makeHotkeysText( sourceLabel, hdX( 20 ), hdY( 418 ), hdX( 445 ), hdY( 26 ), hdPanel ))
		GadgetStaticTextSetText( hint, UnicodeString( L"Press Accept in Options to keep these choices." ) );
	hdButtonDone = makeHotkeysButton( sourceButton, hdX( 364 ), hdY( 453 ), hdX( 112 ), hdY( 32 ), L"Back", hdPanel );

	if (buttonTextures == nullptr || buttonMovies == nullptr || buttonInterface == nullptr || hdButtonDone == nullptr)
	{
		TheWindowManager->winDestroy( hdPanel );
		hdPanel = nullptr;
		buttonTextures = buttonMovies = buttonInterface = nullptr;
		return;
	}

	buttonHDContent = makeComboSideButton( comboBoxDetail, L"HD Content",
		L"Switch between the HD and original textures, cutscenes and interface." );
	updateTexturesButton();
	updateMoviesButton();
	updateInterfaceButton();
}

//-------------------------------------------------------------------------------------------------
/** Initialize the options menu */
//-------------------------------------------------------------------------------------------------
void OptionsMenuInit( WindowLayout *layout, void *userData )
{
	ignoreSelected = TRUE;
	if (TheGameEngine->getQuitting())
		return;
	OptionsLayout = layout;
	if (!pref)
	{
		pref = NEW OptionPreferences;
	}

	SignalUIInteraction(SHELL_SCRIPT_HOOK_OPTIONS_OPENED);

	comboBoxLANIPID				 = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ComboBoxIP" );
	comboBoxLANIP					 = TheWindowManager->winGetWindowFromId( nullptr,  comboBoxLANIPID);
	comboBoxOnlineIPID		 = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ComboBoxOnlineIP" );
	comboBoxOnlineIP			 = TheWindowManager->winGetWindowFromId( nullptr,  comboBoxOnlineIPID);
	checkAlternateMouseID  = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckAlternateMouse" );
	checkAlternateMouse	   = TheWindowManager->winGetWindowFromId( nullptr, checkAlternateMouseID);
	checkRetaliationID		 = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:Retaliation" );
	checkRetaliation	     = TheWindowManager->winGetWindowFromId( nullptr, checkRetaliationID);
	checkDoubleClickAttackMoveID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckDoubleClickAttackMove" );
	checkDoubleClickAttackMove   = TheWindowManager->winGetWindowFromId( nullptr, checkDoubleClickAttackMoveID );
	sliderScrollSpeedID	   = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:SliderScrollSpeed" );
	sliderScrollSpeed		   = TheWindowManager->winGetWindowFromId( nullptr,  sliderScrollSpeedID);
	comboBoxAntiAliasingID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ComboBoxAntiAliasing" );
	comboBoxAntiAliasing   = TheWindowManager->winGetWindowFromId( nullptr, comboBoxAntiAliasingID );
	comboBoxResolutionID   = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ComboBoxResolution" );
	comboBoxResolution     = TheWindowManager->winGetWindowFromId( nullptr, comboBoxResolutionID );
	comboBoxDetailID			 = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ComboBoxDetail" );
	comboBoxDetail		   = TheWindowManager->winGetWindowFromId( nullptr, comboBoxDetailID );

	checkLanguageFilterID  = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckLanguageFilter" );
	checkLanguageFilter    = TheWindowManager->winGetWindowFromId( nullptr, checkLanguageFilterID );
	buttonFirewallRefreshID	= TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonFirewallRefresh" );
	buttonFirewallRefresh		= TheWindowManager->winGetWindowFromId( nullptr, buttonFirewallRefreshID);

#if ENABLE_GUI_HACKS
	// TheSuperHackers @tweak 26/07/2026 The Send Delay feature was obsoleted because it only worked around
	// a source port remapping bug in early 2000s Netgear firewalls. Hide the obsoleted UI element accordingly.
	GameWindow *checkSendDelay = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY("OptionsMenu.wnd:CheckSendDelay"));
	if (checkSendDelay)
		checkSendDelay->winHide(TRUE);
#endif

	checkDrawAnchorID       = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckBoxDrawAnchor" );
	checkDrawAnchor				 = TheWindowManager->winGetWindowFromId( nullptr, checkDrawAnchorID);
	checkMoveAnchorID       = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckBoxMoveAnchor" );
	checkMoveAnchor				 = TheWindowManager->winGetWindowFromId( nullptr, checkMoveAnchorID);

	// Replay camera
	checkSaveCameraID      = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckBoxSaveCamera" );
	checkSaveCamera        = TheWindowManager->winGetWindowFromId( nullptr, checkSaveCameraID );
	checkUseCameraID       = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckBoxUseCamera" );
	checkUseCamera         = TheWindowManager->winGetWindowFromId( nullptr, checkUseCameraID );

//	// Speakers and 3-D Audio
//	checkAudioSurroundID   = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckAudioSurround" );
//	checkAudioSurround     = TheWindowManager->winGetWindowFromId( nullptr, checkAudioSurroundID );
//	checkAudioHardwareID   = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckAudioHardware" );
//	checkAudioHardware     = TheWindowManager->winGetWindowFromId( nullptr, checkAudioHardwareID );
//
	// Volume Controls
	sliderMusicVolumeID    = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:SliderMusicVolume" );
	sliderMusicVolume      = TheWindowManager->winGetWindowFromId( nullptr, sliderMusicVolumeID );
	sliderSFXVolumeID      = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:SliderSFXVolume" );
	sliderSFXVolume        = TheWindowManager->winGetWindowFromId( nullptr, sliderSFXVolumeID );
	sliderVoiceVolumeID    = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:SliderVoiceVolume" );
	sliderVoiceVolume      = TheWindowManager->winGetWindowFromId( nullptr, sliderVoiceVolumeID );
 	sliderGammaID    = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:SliderGamma" );
 	sliderGamma      = TheWindowManager->winGetWindowFromId( nullptr, sliderGammaID );

//	checkBoxLowTextureDetailID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckLowTextureDetail" );
//	checkBoxLowTextureDetail      = TheWindowManager->winGetWindowFromId( nullptr, checkBoxLowTextureDetailID );

	WinAdvancedDisplayID		= TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:WinAdvancedDisplayOptions" );
	WinAdvancedDisplay      = TheWindowManager->winGetWindowFromId( nullptr, WinAdvancedDisplayID );

	ButtonAdvancedAcceptID		= TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonAdvanceAccept" );
	ButtonAdvancedAccept      = TheWindowManager->winGetWindowFromId( nullptr, ButtonAdvancedAcceptID );

	ButtonAdvancedCancelID		= TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonAdvanceBack" );
	ButtonAdvancedCancel      = TheWindowManager->winGetWindowFromId( nullptr, ButtonAdvancedCancelID );

	sliderTextureResolutionID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:LowResSlider" );
	sliderTextureResolution = TheWindowManager->winGetWindowFromId( nullptr, sliderTextureResolutionID );

	check3DShadowsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:Check3DShadows" );
	check3DShadows   = TheWindowManager->winGetWindowFromId( nullptr, check3DShadowsID);

	check2DShadowsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:Check2DShadows" );
	check2DShadows   = TheWindowManager->winGetWindowFromId( nullptr, check2DShadowsID);

	checkCloudShadowsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckCloudShadows" );
	checkCloudShadows   = TheWindowManager->winGetWindowFromId( nullptr, checkCloudShadowsID);

	checkGroundLightingID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckGroundLighting" );
	checkGroundLighting   = TheWindowManager->winGetWindowFromId( nullptr, checkGroundLightingID);

	checkSmoothWaterID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckSmoothWater" );
	checkSmoothWater   = TheWindowManager->winGetWindowFromId( nullptr, checkSmoothWaterID);

	checkExtraAnimationsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckExtraAnimations" );
	checkExtraAnimations   = TheWindowManager->winGetWindowFromId( nullptr, checkExtraAnimationsID);

	checkNoDynamicLodID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckNoDynamicLOD" );
	checkNoDynamicLod   = TheWindowManager->winGetWindowFromId( nullptr, checkNoDynamicLodID);

	checkHeatEffectsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckHeatEffects" );
	checkHeatEffects   = TheWindowManager->winGetWindowFromId( nullptr, checkHeatEffectsID);

	checkUnlockFpsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckUnlockFPS" );
	checkUnlockFps   = TheWindowManager->winGetWindowFromId( nullptr, checkUnlockFpsID);

	checkBuildingOcclusionID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckBehindBuilding" );
	checkBuildingOcclusion   = TheWindowManager->winGetWindowFromId( nullptr, checkBuildingOcclusionID);

	checkPropsID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:CheckShowProps" );
	checkProps   = TheWindowManager->winGetWindowFromId( nullptr, checkPropsID);

	sliderParticleCapID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ParticleCapSlider" );
  sliderParticleCap = TheWindowManager->winGetWindowFromId( nullptr, sliderParticleCapID );

	WinAdvancedDisplay->winHide(TRUE);

	Color color =  GameMakeColor(255,255,255,255);

	widenOptionsMenu();	// before the controls made in code are placed
	initLabelVersion();
	initCheckCenteredHud();
	initHotkeysPanel();
	initRendererButton();
	initHDContentPanel();

	// Choose an IP address, then initialize the IP combo box
	UnsignedInt selectedIP = pref->getLANIPAddress();

	UnicodeString str;
	IPEnumeration IPs;
	EnumeratedIP *IPlist = IPs.getAddresses();
	Int index;
	Int selectedIndex = -1;
	Int count = 0;
	GadgetComboBoxReset(comboBoxLANIP);
	while (IPlist)
	{
		count++;
		str.translate(IPlist->getIPstring());
		index = GadgetComboBoxAddEntry(comboBoxLANIP, str, color);
		GadgetComboBoxSetItemData(comboBoxLANIP, index, (void *)(IPlist->getIP()));
		if (selectedIP == IPlist->getIP())
		{
			selectedIndex = index;
		}
		IPlist = IPlist->getNext();
	}
	if (selectedIndex >= 0)
	{
		GadgetComboBoxSetSelectedPos(comboBoxLANIP, selectedIndex);
	}
	else
	{
		GadgetComboBoxSetSelectedPos(comboBoxLANIP, 0);
		if (IPs.getAddresses())
		{
			pref->setLANIPAddress(IPs.getAddresses()->getIPstring());
		}
	}

	// And now the GameSpy one
	if (comboBoxOnlineIP)
	{
		UnsignedInt selectedIP = pref->getOnlineIPAddress();
		UnicodeString str;
		IPEnumeration IPs;
		EnumeratedIP *IPlist = IPs.getAddresses();
		Int index;
		Int selectedIndex = -1;
		Int count = 0;
		GadgetComboBoxReset(comboBoxOnlineIP);
		while (IPlist)
		{
			count++;
			str.translate(IPlist->getIPstring());
			index = GadgetComboBoxAddEntry(comboBoxOnlineIP, str, color);
			GadgetComboBoxSetItemData(comboBoxOnlineIP, index, (void *)(IPlist->getIP()));
			if (selectedIP == IPlist->getIP())
			{
				selectedIndex = index;
			}
			IPlist = IPlist->getNext();
		}
		if (selectedIndex >= 0)
		{
			GadgetComboBoxSetSelectedPos(comboBoxOnlineIP, selectedIndex);
		}
		else
		{
			GadgetComboBoxSetSelectedPos(comboBoxOnlineIP, 0);
			if (IPs.getAddresses())
			{
				pref->setOnlineIPAddress(IPs.getAddresses()->getIPstring());
			}
		}
	}

#if ENABLE_GUI_HACKS
	// TheSuperHackers @tweak 26/07/2026 The http proxy feature was obsoleted because it did nothing for the UDP game traffic or match sockets.
	// Hide the relevant obsoleted UI elements accordingly.
	NameKeyType textEntryHTTPProxyID = TheNameKeyGenerator->nameToKey("OptionsMenu.wnd:TextEntryHTTPProxy");
	GameWindow *textEntryHTTPProxy = TheWindowManager->winGetWindowFromId(nullptr, textEntryHTTPProxyID);
	if (textEntryHTTPProxy)
		textEntryHTTPProxy->winHide(TRUE);

	NameKeyType staticTextHTTPProxyID = TheNameKeyGenerator->nameToKey("OptionsMenu.wnd:StaticTextHTTPProxy");
	GameWindow *staticTextHTTPProxy = TheWindowManager->winGetWindowFromId(nullptr, staticTextHTTPProxyID);
	if (staticTextHTTPProxy)
		staticTextHTTPProxy->winHide(TRUE);
#endif

	// Firewall Port Override
	GameWindow *textEntryFirewallPortOverride = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY("OptionsMenu.wnd:TextEntryFirewallPortOverride"));
	if (textEntryFirewallPortOverride)
	{
			UnicodeString uStr;
			if (TheGlobalData->m_firewallPortOverride != 0)
			{	AsciiString aStr;
				aStr.format("%d",TheGlobalData->m_firewallPortOverride);
				uStr.translate(aStr);
			}
			GadgetTextEntrySetText(textEntryFirewallPortOverride,uStr);
	}

	// populate anti aliasing modes
	AsciiString selectedAliasingMode = (*pref)["AntiAliasing"];
	GadgetComboBoxReset(comboBoxAntiAliasing);
	AsciiString temp;
	Int i=0;
	for (; i < OptionPreferences::AntiAliasingMode_Count; ++i)
	{
		temp.format("GUI:AntiAliasing%d", i);
		str = TheGameText->fetch( temp );
		index = GadgetComboBoxAddEntry(comboBoxAntiAliasing, str, color);
	}
	Int val = atoi(selectedAliasingMode.str());
	Int pos = 0;

	// TheSuperHackers @info We are converting from human readable value to comboBox entry position
	val = highestBit(val);

	if (val == WW3D::MULTISAMPLE_MODE_NONE)
		pos = OptionPreferences::AntiAliasingMode_OFF;
	else if (val == WW3D::MULTISAMPLE_MODE_2X)
		pos = OptionPreferences::AntiAliasingMode_MSAA_2X;
	else if (val == WW3D::MULTISAMPLE_MODE_4X)
		pos = OptionPreferences::AntiAliasingMode_MSAA_4X;
	else if (val == WW3D::MULTISAMPLE_MODE_8X)
		pos = OptionPreferences::AntiAliasingMode_MSAA_8X;

	if (val < 0 || val > WW3D::MULTISAMPLE_MODE_8X)
	{
		TheWritableGlobalData->m_antiAliasLevel = pos = 0;
	}
	GadgetComboBoxSetSelectedPos(comboBoxAntiAliasing, pos);

	// get resolution from saved preferences file
	AsciiString selectedResolution = (*pref) ["Resolution"];
	Int selectedXRes=DEFAULT_DISPLAY_WIDTH;
	Int selectedYRes=DEFAULT_DISPLAY_HEIGHT;
	Int selectedResIndex=-1;
	if (!selectedResolution.isEmpty())
	{
		//try to parse 2 integers out of string
		if (sscanf(selectedResolution.str(),"%d%d", &selectedXRes, &selectedYRes) != 2)
		{
			selectedXRes=DEFAULT_DISPLAY_WIDTH;
			selectedYRes=DEFAULT_DISPLAY_HEIGHT;
		}
	}

	// populate resolution modes
	GadgetComboBoxReset(comboBoxResolution);
	Int numResolutions = TheDisplay->getDisplayModeCount();
	UnsignedInt displayWidth = TheDisplay->getWidth();
	UnsignedInt displayHeight = TheDisplay->getHeight();

	for( i = 0; i < numResolutions; ++i )
	{	Int xres,yres,bitDepth;
		TheDisplay->getDisplayModeDescription(i,&xres,&yres,&bitDepth);
		str.format(L"%d x %d",xres,yres);
		GadgetComboBoxAddEntry( comboBoxResolution, str, color);
		// TheSuperHackers @bugfix xezon 12/06/2025 Now makes a selection with the active display resolution
		// instead of the resolution read from the Option Preferences, because the active display resolution
		// is the most relevant to make a selection with and the Option Preferences could be wrong.
		if ( xres == displayWidth && yres == displayHeight )
			selectedResIndex=i;
	}

	if (selectedResIndex == -1)
	{
		// TheSuperHackers @bugfix xezon 08/06/2025 Now adds the current resolution instead of defaulting to 800 x 600.
		// This avoids force changing the resolution when the user has set a custom resolution in the Option Preferences.
		Int xres = displayWidth;
		Int yres = displayHeight;
		str.format(L"%d x %d",xres,yres);
		GadgetComboBoxAddEntry( comboBoxResolution, str, color );
		selectedResIndex = GadgetComboBoxGetLength( comboBoxResolution ) - 1;
	}

	GadgetComboBoxSetSelectedPos( comboBoxResolution, selectedResIndex );

	// set the display detail
	// TheSuperHackers @tweak xezon 24/09/2025 The Detail Combo Box now has the same value order as StaticGameLODLevel for simplicity.
	// TheSuperHackers @feature xezon 24/09/2025 The Detail Combo Box now has a new options for "Very High".
	GadgetComboBoxReset(comboBoxDetail);
#if ENABLE_GUI_HACKS
	// TheSuperHackers @tweak xezon 24/09/2025 Show max 4 rows because with the original layout it cannot possibly show 5.
	GadgetComboBoxSetMaxDisplay(comboBoxDetail, 4);
#endif
	GadgetComboBoxAddEntry(comboBoxDetail, TheGameText->fetch("GUI:Low"), color);
	GadgetComboBoxAddEntry(comboBoxDetail, TheGameText->fetch("GUI:Medium"), color);
	GadgetComboBoxAddEntry(comboBoxDetail, TheGameText->fetch("GUI:High"), color);
	GadgetComboBoxAddEntry(comboBoxDetail, TheGameText->FETCH_OR_SUBSTITUTE("GUI:VeryHigh", L"Very High"), color);
	GadgetComboBoxAddEntry(comboBoxDetail, TheGameText->fetch("GUI:Custom"), color);
	static_assert(STATIC_GAME_LOD_COUNT == 5, "Wrong combo box count");

	//Check if level was never set and default to setting most suitable for system.
	if (TheGameLODManager->getStaticLODLevel() == STATIC_GAME_LOD_UNKNOWN)
	{
		TheGameLODManager->setStaticLODLevel(TheGameLODManager->getRecommendedStaticLODLevel());
	}

	GadgetComboBoxSetSelectedPos(comboBoxDetail, (Int)TheGameLODManager->getStaticLODLevel());

	GadgetSliderSetPosition( sliderTextureResolution, 2-WW3D::Get_Texture_Reduction());

	GadgetCheckBoxSetChecked( check3DShadows, TheGlobalData->m_useShadowVolumes);

	GadgetCheckBoxSetChecked( check2DShadows, TheGlobalData->m_useShadowDecals);

	GadgetCheckBoxSetChecked( checkCloudShadows, TheGlobalData->m_useCloudMap);

	GadgetCheckBoxSetChecked( checkGroundLighting, TheGlobalData->m_useLightMap);

	GadgetCheckBoxSetChecked( checkSmoothWater, TheGlobalData->m_showSoftWaterEdge);

	GadgetCheckBoxSetChecked( checkExtraAnimations, !TheGlobalData->m_useDrawModuleLOD);

	GadgetCheckBoxSetChecked( checkNoDynamicLod, !TheGlobalData->m_enableDynamicLOD);

	GadgetCheckBoxSetChecked( checkHeatEffects, TheGlobalData->m_useHeatEffects);

	GadgetCheckBoxSetChecked( checkUnlockFps, !TheGlobalData->m_useFpsLimit);

	GadgetCheckBoxSetChecked( checkBuildingOcclusion, TheGlobalData->m_enableBehindBuildingMarkers);

	GadgetCheckBoxSetChecked( checkProps, TheGlobalData->m_useTrees);
	//checkProps->winEnable(false);	//gray out the option for now.

	GadgetSliderSetPosition( sliderParticleCap, TheGlobalData->m_maxParticleCount );

	//set language filter
	AsciiString languageFilter = (*pref)["LanguageFilter"];
	if (languageFilter == "true" )
	{
		GadgetCheckBoxSetChecked( checkLanguageFilter, true);
		TheWritableGlobalData->m_languageFilterPref = true;
	}
	else
	{
		GadgetCheckBoxSetChecked( checkLanguageFilter, false);
		TheWritableGlobalData->m_languageFilterPref = false;
	}

	//set replay camera
	if (pref->saveCameraInReplays())
	{
		GadgetCheckBoxSetChecked( checkSaveCamera, true);
		TheWritableGlobalData->m_saveCameraInReplay = true;
	}
	else
	{
		GadgetCheckBoxSetChecked( checkSaveCamera, false);
		TheWritableGlobalData->m_saveCameraInReplay = false;
	}
	if (pref->useCameraInReplays())
	{
		GadgetCheckBoxSetChecked( checkUseCamera, true);
		TheWritableGlobalData->m_useCameraInReplay = true;
	}
	else
	{
		GadgetCheckBoxSetChecked( checkUseCamera, false);
		TheWritableGlobalData->m_useCameraInReplay = false;
	}

	//set scroll options
	AsciiString test = (*pref)["DrawScrollAnchor"];
	DEBUG_LOG(("DrawScrollAnchor == [%s]", test.str()));
	if (test == "yes" || (test.isEmpty() && TheInGameUI->getDrawRMBScrollAnchor()))
	{
		GadgetCheckBoxSetChecked( checkDrawAnchor, true);
		TheInGameUI->setDrawRMBScrollAnchor(true);
	}
	else
	{
		GadgetCheckBoxSetChecked( checkDrawAnchor, false);
		TheInGameUI->setDrawRMBScrollAnchor(false);
	}
	test = (*pref)["MoveScrollAnchor"];
	DEBUG_LOG(("MoveScrollAnchor == [%s]", test.str()));
	if (test == "yes" || (test.isEmpty() && TheInGameUI->getMoveRMBScrollAnchor()))
	{
		GadgetCheckBoxSetChecked( checkMoveAnchor, true);
		TheInGameUI->setMoveRMBScrollAnchor(true);
	}
	else
	{
		GadgetCheckBoxSetChecked( checkMoveAnchor, false);
		TheInGameUI->setMoveRMBScrollAnchor(false);
	}

//	// Audio Init shiznat
//	GadgetCheckBoxSetChecked(checkAudioHardware, TheAudio->getHardwareAccelerated());
//	GadgetCheckBoxSetChecked(checkAudioSurround, TheAudio->getSpeakerSurround());

	// set the mouse mode
	GadgetCheckBoxSetChecked(checkAlternateMouse, TheGlobalData->m_useAlternateMouse);
	GadgetCheckBoxSetChecked(checkRetaliation, TheGlobalData->m_clientRetaliationModeEnabled);
	GadgetCheckBoxSetChecked( checkDoubleClickAttackMove, TheGlobalData->m_doubleClickAttackMove );

	// set scroll speed slider
	// TheSuperHackers @tweak xezon 11/07/2025 No longer sets the slider position if the user setting
	// is set beyond the slider limits. This gives the user more freedom to customize the scroll
	// speed. The slider value remains 0.
	Int scrollPos = (Int)(TheGlobalData->m_keyboardScrollFactor*100.0f);
	Int scrollMin, scrollMax;
	GadgetSliderGetMinMax( sliderScrollSpeed, &scrollMin, &scrollMax );
	if (scrollPos >= scrollMin && scrollPos <= scrollMax)
	{
		GadgetSliderSetPosition( sliderScrollSpeed, scrollPos );
	}
	DEBUG_LOG(("Scroll Speed %d", scrollPos));

 	// set volume sliders

	// set music volume slider
	GadgetSliderSetPosition( sliderMusicVolume, REAL_TO_INT(pref->getMusicVolume()) );

	//set SFX volume slider
	Real maxVolume = MAX( pref->getSoundVolume(), pref->get3DSoundVolume() );
	GadgetSliderSetPosition( sliderSFXVolume, REAL_TO_INT( maxVolume ) );

	//set voice volume slider
	GadgetSliderSetPosition( sliderVoiceVolume, REAL_TO_INT(pref->getSpeechVolume()) );

	// set the gamma slider
 	GadgetSliderSetPosition( sliderGamma, REAL_TO_INT(pref->getGammaValue()) );

	// show menu
	layout->hide( FALSE );

	// set keyboard focus to main parent
	NameKeyType parentID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:OptionsMenuParent" );
	GameWindow *parent = TheWindowManager->winGetWindowFromId( nullptr, parentID );
	TheWindowManager->winSetFocus( parent );

	if( (TheGameLogic->isInGame() && TheGameLogic->getGameMode() != GAME_SHELL) || TheGameSpyInfo )
	{
		// disable controls that you can't change the options for in game
		comboBoxLANIP->winEnable(FALSE);

		if (comboBoxOnlineIP)
			comboBoxOnlineIP->winEnable(FALSE);

		buttonFirewallRefresh->winEnable(FALSE);

		if (comboBoxDetail)
			comboBoxDetail->winEnable(FALSE);

		if (comboBoxResolution)
			comboBoxResolution->winEnable(FALSE);

		if (textEntryFirewallPortOverride)
			textEntryFirewallPortOverride->winEnable(FALSE);

//		if (checkAudioSurround)
//			checkAudioSurround->winEnable(FALSE);
//
//		if (checkAudioHardware)
//			checkAudioHardware->winEnable(FALSE);
	}


	TheWindowManager->winSetModal(parent);
	ignoreSelected = FALSE;
}

//-------------------------------------------------------------------------------------------------
/** options menu shutdown method */
//-------------------------------------------------------------------------------------------------
void OptionsMenuShutdown( WindowLayout *layout, void *userData )
{
/* moved into the back button stuff
	if (pref)
	{
		pref->write();
		delete pref;
		pref = nullptr;
	}

	comboBoxIP = nullptr;

	// hide menu
	layout->hide( TRUE );

	// our shutdown is complete
	TheShell->shutdownComplete( layout );
*/

}

//-------------------------------------------------------------------------------------------------
/** options menu update method */
//-------------------------------------------------------------------------------------------------
void OptionsMenuUpdate( WindowLayout *layout, void *userData )
{

}

//-------------------------------------------------------------------------------------------------
/** Options menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType OptionsMenuInput( GameWindow *window, UnsignedInt msg,
																			 WindowMsgData mData1, WindowMsgData mData2 )
{

	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CHAR:
		{
			UnsignedByte key = mData1;
			UnsignedByte state = mData2;

			switch( key )
			{

				// ----------------------------------------------------------------------------------------
				case KEY_ESC:
				{

					//
					// send a simulated selected event to the parent window of the
					// back/exit button
					//
					if( BitIsSet( state, KEY_STATE_UP ) )
					{
						NameKeyType buttonID = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonBack" );
						GameWindow *button = TheWindowManager->winGetWindowFromId( window, buttonID );

						TheWindowManager->winSendSystemMsg( window, GBM_SELECTED,
																								(WindowMsgData)button, buttonID );

					}

					// don't let key fall through anywhere else
					return MSG_HANDLED;

				}

			}

		}

	}

	return MSG_IGNORED;

}

//-------------------------------------------------------------------------------------------------
/** options menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType OptionsMenuSystem( GameWindow *window, UnsignedInt msg,
																				WindowMsgData mData1, WindowMsgData mData2 )
{
	static NameKeyType buttonBack = NAMEKEY_INVALID;
	static NameKeyType buttonDefaults = NAMEKEY_INVALID;
	static NameKeyType buttonAccept = NAMEKEY_INVALID;
	static NameKeyType buttonReplayMenu = NAMEKEY_INVALID;
	static NameKeyType buttonKeyboardOptionsMenu = NAMEKEY_INVALID;

	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CREATE:
		{

			// get ids for our children controls
			buttonBack = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonBack" );
			buttonDefaults = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonDefaults" );
			buttonAccept = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonAccept" );
			buttonKeyboardOptionsMenu = TheNameKeyGenerator->nameToKey( "OptionsMenu.wnd:ButtonKeyboardOptions" );

			break;

		}

		//---------------------------------------------------------------------------------------------
		case GWM_DESTROY:
		{

			break;

		}

		// --------------------------------------------------------------------------------------------
		case GWM_INPUT_FOCUS:
		{

			// if we're givin the opportunity to take the keyboard focus we must say we want it
			if( mData1 == TRUE )
				*(Bool *)mData2 = TRUE;

			return MSG_HANDLED;

		}

		//---------------------------------------------------------------------------------------------
		case GCM_SELECTED:
			{
				if(ignoreSelected)
					break;
				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();

				if (controlID == comboBoxDetailID)
				{
					Int index;
					GadgetComboBoxGetSelectedPos( comboBoxDetail, &index );
					if(index != STATIC_GAME_LOD_CUSTOM)
						break;

					showAdvancedOptions();
				}
			break;
		}

		//---------------------------------------------------------------------------------------------
		case GBM_SELECTED:
		{
			if(ignoreSelected)
				break;
			GameWindow *control = (GameWindow *)mData1;
			Int controlID = control->winGetWindowId();

			if (control != nullptr && control == buttonRenderer)
			{
				rendererModern = !rendererModern;
				updateRendererButton();
			}
			else if (control != nullptr && control == buttonHDContent)
			{
				showHDPanel();
			}
			else if( controlID == buttonBack )
			{
				// go back one screen
				//TheShell->pop();

				delete pref;
				pref = nullptr;

				comboBoxLANIP = nullptr;
				comboBoxOnlineIP = nullptr;

				if(GameSpyIsOverlayOpen(GSOVERLAY_OPTIONS))
					GameSpyCloseOverlay(GSOVERLAY_OPTIONS);
				else
				{
					DestroyOptionsLayout();
				}

			}
			else if (controlID == buttonAccept )
			{
				saveOptions();

				if (pref)
				{
					pref->write();
					delete pref;
					pref = nullptr;
				}

				comboBoxLANIP = nullptr;
				comboBoxOnlineIP = nullptr;

				if(!TheGameLogic->isInGame() || TheGameLogic->isInShellGame())
					destroyQuitMenu(); // if we're in a game, the change res then enter the same kind of game, we nee the quit menu to be gone.


				if(GameSpyIsOverlayOpen(GSOVERLAY_OPTIONS))
					GameSpyCloseOverlay(GSOVERLAY_OPTIONS);
				else
				{
					DestroyOptionsLayout();
					if (dispChanged)
					{
						DoResolutionDialog();
					}
				}

			}
			else if (controlID == buttonDefaults )
			{
				setDefaults();
			}
			else if (controlID == ButtonAdvancedAcceptID )
			{
				acceptAdvancedOptions();

			}
			else if (controlID == ButtonAdvancedCancelID )
			{
				cancelAdvancedOptions();
			}
			else if ( controlID == buttonKeyboardOptionsMenu )
			{
				// Remaster @feature This button now opens the Hotkeys panel made in initHotkeysPanel().
				showHotkeysPanel();
			}
			else if(controlID == checkDrawAnchorID )
      {
        if( GadgetCheckBoxIsChecked( control ) )
        {
          	TheInGameUI->setDrawRMBScrollAnchor(true);
          	(*pref)["DrawScrollAnchor"] = "yes";
        }
				else
        {
          	TheInGameUI->setDrawRMBScrollAnchor(false);
          	(*pref)["DrawScrollAnchor"] = "no";
        }
      }
			else if(controlID == checkMoveAnchorID )
      {
        if( GadgetCheckBoxIsChecked( control ) )
        {
          	TheInGameUI->setMoveRMBScrollAnchor(true);
          	(*pref)["MoveScrollAnchor"] = "yes";
        }
				else
        {
          	TheInGameUI->setMoveRMBScrollAnchor(false);
          	(*pref)["MoveScrollAnchor"] = "no";
        }
      }
			else if(controlID == checkSaveCameraID )
      {
        if( GadgetCheckBoxIsChecked( control ) )
        {
          	TheWritableGlobalData->m_saveCameraInReplay = true;
          	(*pref)["SaveCameraInReplays"] = "yes";
        }
				else
        {
          	TheWritableGlobalData->m_saveCameraInReplay = false;
          	(*pref)["SaveCameraInReplays"] = "no";
        }
      }
			else if(controlID == checkUseCameraID )
      {
        if( GadgetCheckBoxIsChecked( control ) )
        {
          	TheWritableGlobalData->m_useCameraInReplay = true;
          	(*pref)["UseCameraInReplays"] = "yes";
        }
				else
        {
          	TheWritableGlobalData->m_useCameraInReplay = false;
          	(*pref)["UseCameraInReplays"] = "no";
        }
      }
			else if (controlID == buttonFirewallRefreshID)
			{
				// setting the behavior to unknown will force the firewall helper to detect the firewall behavior
				// the next time we log into gamespy/WOL/whatever.
				char num[16];
				num[0] = 0;
				TheWritableGlobalData->m_firewallBehavior = FirewallHelperClass::FIREWALL_TYPE_UNKNOWN;
				itoa(TheGlobalData->m_firewallBehavior, num, 10);
				AsciiString numstr;
				numstr = num;
				(*pref)["FirewallBehavior"] = numstr;
			}
			break;

		}

		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;

}
