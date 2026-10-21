using System.CodeDom.Compiler;
using System.ComponentModel;
using System.Diagnostics;
using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using System.Resources;
using System.Runtime.CompilerServices;

namespace _3S.CoDeSys.AlarmConfigurationEditors;

[GeneratedCode("System.Resources.Tools.StronglyTypedResourceBuilder", "4.0.0.0")]
[DebuggerNonUserCode]
[CompilerGenerated]
internal class Strings
{
	private static ResourceManager resourceMan;

	private static CultureInfo resourceCulture;

	[EditorBrowsable(EditorBrowsableState.Advanced)]
	internal static ResourceManager ResourceManager
	{
		get
		{
			if (resourceMan == null)
			{
				resourceMan = new ResourceManager("_3S.CoDeSys.AlarmConfigurationEditors.Strings", typeof(Strings).Assembly);
			}
			return resourceMan;
		}
	}

	[EditorBrowsable(EditorBrowsableState.Advanced)]
	internal static CultureInfo Culture
	{
		get
		{
			return resourceCulture;
		}
		set
		{
			resourceCulture = value;
		}
	}

	internal static string AcknowledgeMethod_Tooltip => ResourceManager.GetString("AcknowledgeMethod_Tooltip", resourceCulture);

	internal static string AddAlarmNotificationTreeTableNodeAction_Description => ResourceManager.GetString("AddAlarmNotificationTreeTableNodeAction_Description", resourceCulture);

	internal static string AddAlarmTreeTableNodeAction_Description => ResourceManager.GetString("AddAlarmTreeTableNodeAction_Description", resourceCulture);

	internal static string AdditionalParameterStructure_Text => ResourceManager.GetString("AdditionalParameterStructure_Text", resourceCulture);

	internal static string AdditionalParameterStructureEmpty_Text => ResourceManager.GetString("AdditionalParameterStructureEmpty_Text", resourceCulture);

	internal static string AdditionalParameterStructureLValue_Title => ResourceManager.GetString("AdditionalParameterStructureLValue_Title", resourceCulture);

	internal static string AdditionalParameterStructureMandatory_Title => ResourceManager.GetString("AdditionalParameterStructureMandatory_Title", resourceCulture);

	internal static string AdditionalParameterStructureRValue_Title => ResourceManager.GetString("AdditionalParameterStructureRValue_Title", resourceCulture);

	internal static string AdditionalParameterStructureType_Title => ResourceManager.GetString("AdditionalParameterStructureType_Title", resourceCulture);

	internal static string AddLatchVarColumnCommandDescription => ResourceManager.GetString("AddLatchVarColumnCommandDescription", resourceCulture);

	internal static string AddLatchVarColumnCommandName => ResourceManager.GetString("AddLatchVarColumnCommandName", resourceCulture);

	internal static string AddLatchVariable_Message => ResourceManager.GetString("AddLatchVariable_Message", resourceCulture);

	internal static string AddLatchVariableAction_Description => ResourceManager.GetString("AddLatchVariableAction_Description", resourceCulture);

	internal static string AddMessageAction_Description => ResourceManager.GetString("AddMessageAction_Description", resourceCulture);

	internal static string AddMessageColumnCommandDescription => ResourceManager.GetString("AddMessageColumnCommandDescription", resourceCulture);

	internal static string AddMessageColumnCommandName => ResourceManager.GetString("AddMessageColumnCommandName", resourceCulture);

	internal static string AddNewAlarmHint_Text => ResourceManager.GetString("AddNewAlarmHint_Text", resourceCulture);

	internal static string AddNewNotificationActionHint_Text => ResourceManager.GetString("AddNewNotificationActionHint_Text", resourceCulture);

	internal static string AlarmClassNotFound_Error => ResourceManager.GetString("AlarmClassNotFound_Error", resourceCulture);

	internal static string AlarmClassObject_Name => ResourceManager.GetString("AlarmClassObject_Name", resourceCulture);

	internal static string AlarmClassObjectEditor_Description => ResourceManager.GetString("AlarmClassObjectEditor_Description", resourceCulture);

	internal static string AlarmClassTemplateObject_Name => ResourceManager.GetString("AlarmClassTemplateObject_Name", resourceCulture);

	internal static string AlarmClassTemplateObjectEditor_Description => ResourceManager.GetString("AlarmClassTemplateObjectEditor_Description", resourceCulture);

	internal static string AlarmConfigCommandCategoryDescription => ResourceManager.GetString("AlarmConfigCommandCategoryDescription", resourceCulture);

	internal static string AlarmConfigCommandCategoryText => ResourceManager.GetString("AlarmConfigCommandCategoryText", resourceCulture);

	internal static string AlarmExImportFileFilterCsv_Text => ResourceManager.GetString("AlarmExImportFileFilterCsv_Text", resourceCulture);

	internal static string AlarmExportTitle_Text => ResourceManager.GetString("AlarmExportTitle_Text", resourceCulture);

	internal static string AlarmGroupObject_Name => ResourceManager.GetString("AlarmGroupObject_Name", resourceCulture);

	internal static string AlarmGroupObjectEditor_Description => ResourceManager.GetString("AlarmGroupObjectEditor_Description", resourceCulture);

	internal static string AlarmIDAlreadyExists_Error => ResourceManager.GetString("AlarmIDAlreadyExists_Error", resourceCulture);

	internal static string AlarmImportTitle_Text => ResourceManager.GetString("AlarmImportTitle_Text", resourceCulture);

	internal static string AlarmStateActive_Name => ResourceManager.GetString("AlarmStateActive_Name", resourceCulture);

	internal static string AlarmStateActiveAcknowledged_Name => ResourceManager.GetString("AlarmStateActiveAcknowledged_Name", resourceCulture);

	internal static string AlarmStateNormal_Name => ResourceManager.GetString("AlarmStateNormal_Name", resourceCulture);

	internal static string AlarmStateTransitionACK_Name => ResourceManager.GetString("AlarmStateTransitionACK_Name", resourceCulture);

	internal static string AlarmStateTransitionActivate_Name => ResourceManager.GetString("AlarmStateTransitionActivate_Name", resourceCulture);

	internal static string AlarmStateTransitionConfirm_Name => ResourceManager.GetString("AlarmStateTransitionConfirm_Name", resourceCulture);

	internal static string AlarmStateTransitionDeactivate_Name => ResourceManager.GetString("AlarmStateTransitionDeactivate_Name", resourceCulture);

	internal static string AlarmStateWaitingForConfirmation_Name => ResourceManager.GetString("AlarmStateWaitingForConfirmation_Name", resourceCulture);

	internal static string AlarmStorageCsvExportCommandDescription => ResourceManager.GetString("AlarmStorageCsvExportCommandDescription", resourceCulture);

	internal static string AlarmStorageCsvExportCommandName => ResourceManager.GetString("AlarmStorageCsvExportCommandName", resourceCulture);

	internal static string AlarmStorageExportAborted_Message => ResourceManager.GetString("AlarmStorageExportAborted_Message", resourceCulture);

	internal static string AlarmStorageExportApplicationNotOnline_Error => ResourceManager.GetString("AlarmStorageExportApplicationNotOnline_Error", resourceCulture);

	internal static string AlarmStorageExportCompletedSuccessfully_Message => ResourceManager.GetString("AlarmStorageExportCompletedSuccessfully_Message", resourceCulture);

	internal static string AlarmStorageExportDefaultLanguage_Text => ResourceManager.GetString("AlarmStorageExportDefaultLanguage_Text", resourceCulture);

	internal static string AlarmStorageExportEmptyStorage_Error => ResourceManager.GetString("AlarmStorageExportEmptyStorage_Error", resourceCulture);

	internal static string AlarmStorageExportFileFilterCsv_Text => ResourceManager.GetString("AlarmStorageExportFileFilterCsv_Text", resourceCulture);

	internal static string AlarmStorageExportGetMinMaxTimestamps_Error => ResourceManager.GetString("AlarmStorageExportGetMinMaxTimestamps_Error", resourceCulture);

	internal static string AlarmStorageExportGetMinMaxTimestampsBusy_Error => ResourceManager.GetString("AlarmStorageExportGetMinMaxTimestampsBusy_Error", resourceCulture);

	internal static string AlarmStorageExportGetMinMaxTimestampsNoResponse_Error => ResourceManager.GetString("AlarmStorageExportGetMinMaxTimestampsNoResponse_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidDateFormat_Error => ResourceManager.GetString("AlarmStorageExportInvalidDateFormat_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidExportFormat_Error => ResourceManager.GetString("AlarmStorageExportInvalidExportFormat_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidLocalTime_Error => ResourceManager.GetString("AlarmStorageExportInvalidLocalTime_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidRealFormat_Error => ResourceManager.GetString("AlarmStorageExportInvalidRealFormat_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidSorting_Error => ResourceManager.GetString("AlarmStorageExportInvalidSorting_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidTimeFormat_Error => ResourceManager.GetString("AlarmStorageExportInvalidTimeFormat_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidTimestamp_Error => ResourceManager.GetString("AlarmStorageExportInvalidTimestamp_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidTimestampRange_Error => ResourceManager.GetString("AlarmStorageExportInvalidTimestampRange_Error", resourceCulture);

	internal static string AlarmStorageExportInvalidTimestampRange2_Error => ResourceManager.GetString("AlarmStorageExportInvalidTimestampRange2_Error", resourceCulture);

	internal static string AlarmStorageExportLatchVarValue_Text => ResourceManager.GetString("AlarmStorageExportLatchVarValue_Text", resourceCulture);

	internal static string AlarmStorageExportNoApplication_Error => ResourceManager.GetString("AlarmStorageExportNoApplication_Error", resourceCulture);

	internal static string AlarmStorageExportNoExportFile_Error => ResourceManager.GetString("AlarmStorageExportNoExportFile_Error", resourceCulture);

	internal static string AlarmStorageExportNoFilePath_Error => ResourceManager.GetString("AlarmStorageExportNoFilePath_Error", resourceCulture);

	internal static string AlarmStorageExportNullParam_Error => ResourceManager.GetString("AlarmStorageExportNullParam_Error", resourceCulture);

	internal static string AlarmStorageExportPotentialFormatStringConflict_Error => ResourceManager.GetString("AlarmStorageExportPotentialFormatStringConflict_Error", resourceCulture);

	internal static string AlarmStorageExportProgressReading_Text => ResourceManager.GetString("AlarmStorageExportProgressReading_Text", resourceCulture);

	internal static string AlarmStorageExportProgressRows_Text => ResourceManager.GetString("AlarmStorageExportProgressRows_Text", resourceCulture);

	internal static string AlarmStorageExportProgressRowsRead_Text => ResourceManager.GetString("AlarmStorageExportProgressRowsRead_Text", resourceCulture);

	internal static string AlarmStorageExportRead_Error => ResourceManager.GetString("AlarmStorageExportRead_Error", resourceCulture);

	internal static string AlarmStorageExportReadBusy_Error => ResourceManager.GetString("AlarmStorageExportReadBusy_Error", resourceCulture);

	internal static string AlarmStorageExportReadNoResponse_Error => ResourceManager.GetString("AlarmStorageExportReadNoResponse_Error", resourceCulture);

	internal static string AlarmStorageExportTitle_Text => ResourceManager.GetString("AlarmStorageExportTitle_Text", resourceCulture);

	internal static string AlarmStorageExportTriggerValue_Text => ResourceManager.GetString("AlarmStorageExportTriggerValue_Text", resourceCulture);

	internal static string AlarmStorageExportUnknownApplication_Error => ResourceManager.GetString("AlarmStorageExportUnknownApplication_Error", resourceCulture);

	internal static string AlarmStorageExportWrongParamCount_Error => ResourceManager.GetString("AlarmStorageExportWrongParamCount_Error", resourceCulture);

	internal static string AlarmStorageNone_Text => ResourceManager.GetString("AlarmStorageNone_Text", resourceCulture);

	internal static string AlarmStorageNotFound_Error => ResourceManager.GetString("AlarmStorageNotFound_Error", resourceCulture);

	internal static string AlarmTableAlarmClass_Title => ResourceManager.GetString("AlarmTableAlarmClass_Title", resourceCulture);

	internal static string AlarmTableDeactivation_Title => ResourceManager.GetString("AlarmTableDeactivation_Title", resourceCulture);

	internal static string AlarmTableDetails_Title => ResourceManager.GetString("AlarmTableDetails_Title", resourceCulture);

	internal static string AlarmTableHigherPrioAlarm_Title => ResourceManager.GetString("AlarmTableHigherPrioAlarm_Title", resourceCulture);

	internal static string AlarmTableID_Title => ResourceManager.GetString("AlarmTableID_Title", resourceCulture);

	internal static string AlarmTableLatchVar_Title => ResourceManager.GetString("AlarmTableLatchVar_Title", resourceCulture);

	internal static string AlarmTableMessage_Title => ResourceManager.GetString("AlarmTableMessage_Title", resourceCulture);

	internal static string AlarmTableMinPendingTime_Title => ResourceManager.GetString("AlarmTableMinPendingTime_Title", resourceCulture);

	internal static string AlarmTableObservationType_Title => ResourceManager.GetString("AlarmTableObservationType_Title", resourceCulture);

	internal static string ChangeAcknowledgeMethodAction_Description => ResourceManager.GetString("ChangeAcknowledgeMethodAction_Description", resourceCulture);

	internal static string ChangeAcknowledgeSeparatelyAction_Description => ResourceManager.GetString("ChangeAcknowledgeSeparatelyAction_Description", resourceCulture);

	internal static string ChangeAdditionalParameterStructureComponentsAssignmentAction_Description => ResourceManager.GetString("ChangeAdditionalParameterStructureComponentsAssignmentAction_Description", resourceCulture);

	internal static string ChangeAlarmAdditionalMessageTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmAdditionalMessageTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmClassTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmClassTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmDeactivationTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmDeactivationTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmDetailsTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmDetailsTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmIDTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmIDTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmLatchVariableAction_Description => ResourceManager.GetString("ChangeAlarmLatchVariableAction_Description", resourceCulture);

	internal static string ChangeAlarmMessageTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmMessageTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmNotificationDetailsTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmNotificationDetailsTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmNotificationTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmNotificationTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmObservationTypeTreeTableNodeAction_Description => ResourceManager.GetString("ChangeAlarmObservationTypeTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeAlarmStorageAction_Description => ResourceManager.GetString("ChangeAlarmStorageAction_Description", resourceCulture);

	internal static string ChangeArchiveFlagAction_Description => ResourceManager.GetString("ChangeArchiveFlagAction_Description", resourceCulture);

	internal static string ChangeBackgroundColorTreeTableNodeAction_Description => ResourceManager.GetString("ChangeBackgroundColorTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeBitmapTreeTableNodeAction_Description => ResourceManager.GetString("ChangeBitmapTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeBufferedWritingAction_Description => ResourceManager.GetString("ChangeBufferedWritingAction_Description", resourceCulture);

	internal static string ChangeCompareExpression_Description => ResourceManager.GetString("ChangeCompareExpression_Description", resourceCulture);

	internal static string ChangeCountRecordsAction_Description => ResourceManager.GetString("ChangeCountRecordsAction_Description", resourceCulture);

	internal static string ChangeCreateBackupAction_Description => ResourceManager.GetString("ChangeCreateBackupAction_Description", resourceCulture);

	internal static string ChangeDeactivationAlarmGroupAction_Description => ResourceManager.GetString("ChangeDeactivationAlarmGroupAction_Description", resourceCulture);

	internal static string ChangeExecutableAction_Description => ResourceManager.GetString("ChangeExecutableAction_Description", resourceCulture);

	internal static string ChangeFileLimitAction_Description => ResourceManager.GetString("ChangeFileLimitAction_Description", resourceCulture);

	internal static string ChangeFontTreeTableNodeAction_Description => ResourceManager.GetString("ChangeFontTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeFunctionblockAction_Description => ResourceManager.GetString("ChangeFunctionblockAction_Description", resourceCulture);

	internal static string ChangeHigherPrioAlarmAction_Description => ResourceManager.GetString("ChangeHigherPrioAlarmAction_Description", resourceCulture);

	internal static string ChangeHysteresis_Description => ResourceManager.GetString("ChangeHysteresis_Description", resourceCulture);

	internal static string ChangeLowerBoundComparison_Description => ResourceManager.GetString("ChangeLowerBoundComparison_Description", resourceCulture);

	internal static string ChangeLowerBoundExpression_Description => ResourceManager.GetString("ChangeLowerBoundExpression_Description", resourceCulture);

	internal static string ChangeLValueAction_Description => ResourceManager.GetString("ChangeLValueAction_Description", resourceCulture);

	internal static string ChangeMessageAction_Description => ResourceManager.GetString("ChangeMessageAction_Description", resourceCulture);

	internal static string ChangeMinPendingTimeAction_Description => ResourceManager.GetString("ChangeMinPendingTimeAction_Description", resourceCulture);

	internal static string ChangeObservedExpression_Description => ResourceManager.GetString("ChangeObservedExpression_Description", resourceCulture);

	internal static string ChangeParametersAction_Description => ResourceManager.GetString("ChangeParametersAction_Description", resourceCulture);

	internal static string ChangePriorityAction_Description => ResourceManager.GetString("ChangePriorityAction_Description", resourceCulture);

	internal static string ChangeRValueAction_Description => ResourceManager.GetString("ChangeRValueAction_Description", resourceCulture);

	internal static string ChangeSingleComparison_Description => ResourceManager.GetString("ChangeSingleComparison_Description", resourceCulture);

	internal static string ChangeStorageFormatAction_Description => ResourceManager.GetString("ChangeStorageFormatAction_Description", resourceCulture);

	internal static string ChangeStorageSizeAction_Description => ResourceManager.GetString("ChangeStorageSizeAction_Description", resourceCulture);

	internal static string ChangeStorageSizeUnitAction_Description => ResourceManager.GetString("ChangeStorageSizeUnitAction_Description", resourceCulture);

	internal static string ChangeSubdirectoryAction_Description => ResourceManager.GetString("ChangeSubdirectoryAction_Description", resourceCulture);

	internal static string ChangeTextListAction_Description => ResourceManager.GetString("ChangeTextListAction_Description", resourceCulture);

	internal static string ChangeTransparentColorTreeTableNodeAction_Description => ResourceManager.GetString("ChangeTransparentColorTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeTransparentTreeTableNodeAction_Description => ResourceManager.GetString("ChangeTransparentTreeTableNodeAction_Description", resourceCulture);

	internal static string ChangeUpperBoundComparison_Description => ResourceManager.GetString("ChangeUpperBoundComparison_Description", resourceCulture);

	internal static string ChangeUpperBoundExpression_Description => ResourceManager.GetString("ChangeUpperBoundExpression_Description", resourceCulture);

	internal static string CompareAdditionalMessageID_Text => ResourceManager.GetString("CompareAdditionalMessageID_Text", resourceCulture);

	internal static string CompareAlarm_Text => ResourceManager.GetString("CompareAlarm_Text", resourceCulture);

	internal static string CompareAlarmClass_Text => ResourceManager.GetString("CompareAlarmClass_Text", resourceCulture);

	internal static string CompareAlarmClassAcknowledgeSeparately_Text => ResourceManager.GetString("CompareAlarmClassAcknowledgeSeparately_Text", resourceCulture);

	internal static string CompareAlarmClassAcknowledgmentMethod_Text => ResourceManager.GetString("CompareAlarmClassAcknowledgmentMethod_Text", resourceCulture);

	internal static string CompareAlarmClassArchiving_Text => ResourceManager.GetString("CompareAlarmClassArchiving_Text", resourceCulture);

	internal static string CompareAlarmClassDetails_Text => ResourceManager.GetString("CompareAlarmClassDetails_Text", resourceCulture);

	internal static string CompareAlarmClassExecutedDuring_Text => ResourceManager.GetString("CompareAlarmClassExecutedDuring_Text", resourceCulture);

	internal static string CompareAlarmClassNotificationAction_Text => ResourceManager.GetString("CompareAlarmClassNotificationAction_Text", resourceCulture);

	internal static string CompareAlarmClassNotificationActions_Text => ResourceManager.GetString("CompareAlarmClassNotificationActions_Text", resourceCulture);

	internal static string CompareAlarmClassPriority_Text => ResourceManager.GetString("CompareAlarmClassPriority_Text", resourceCulture);

	internal static string CompareAlarmHigherPrioAlarm_Text => ResourceManager.GetString("CompareAlarmHigherPrioAlarm_Text", resourceCulture);

	internal static string CompareAlarmID_Text => ResourceManager.GetString("CompareAlarmID_Text", resourceCulture);

	internal static string CompareAlarmLatchVar_Text => ResourceManager.GetString("CompareAlarmLatchVar_Text", resourceCulture);

	internal static string CompareAlarmMinPendingTime_Text => ResourceManager.GetString("CompareAlarmMinPendingTime_Text", resourceCulture);

	internal static string CompareAlarmObservationType_Text => ResourceManager.GetString("CompareAlarmObservationType_Text", resourceCulture);

	internal static string CompareAlarms_Text => ResourceManager.GetString("CompareAlarms_Text", resourceCulture);

	internal static string CompareArchiving_Text => ResourceManager.GetString("CompareArchiving_Text", resourceCulture);

	internal static string CompareCallNotifiable_Text => ResourceManager.GetString("CompareCallNotifiable_Text", resourceCulture);

	internal static string CompareCallNotifiableAdditionalParameterStructure_Text => ResourceManager.GetString("CompareCallNotifiableAdditionalParameterStructure_Text", resourceCulture);

	internal static string CompareCallNotifiableFunctionBlockInstance_Text => ResourceManager.GetString("CompareCallNotifiableFunctionBlockInstance_Text", resourceCulture);

	internal static string CompareDeactivation_Text => ResourceManager.GetString("CompareDeactivation_Text", resourceCulture);

	internal static string CompareDisplayOptions_Text => ResourceManager.GetString("CompareDisplayOptions_Text", resourceCulture);

	internal static string CompareDisplayOptionsBackgroundColor_Text => ResourceManager.GetString("CompareDisplayOptionsBackgroundColor_Text", resourceCulture);

	internal static string CompareDisplayOptionsBitmap_Text => ResourceManager.GetString("CompareDisplayOptionsBitmap_Text", resourceCulture);

	internal static string CompareDisplayOptionsBitmapID_Text => ResourceManager.GetString("CompareDisplayOptionsBitmapID_Text", resourceCulture);

	internal static string CompareDisplayOptionsBitmapTransparent_Text => ResourceManager.GetString("CompareDisplayOptionsBitmapTransparent_Text", resourceCulture);

	internal static string CompareDisplayOptionsBitmapTransparentColor_Text => ResourceManager.GetString("CompareDisplayOptionsBitmapTransparentColor_Text", resourceCulture);

	internal static string CompareDisplayOptionsFont_Text => ResourceManager.GetString("CompareDisplayOptionsFont_Text", resourceCulture);

	internal static string CompareDisplayOptionsFontColor_Text => ResourceManager.GetString("CompareDisplayOptionsFontColor_Text", resourceCulture);

	internal static string CompareDisplayOptionsFontName_Text => ResourceManager.GetString("CompareDisplayOptionsFontName_Text", resourceCulture);

	internal static string CompareDisplayOptionsFontSize_Text => ResourceManager.GetString("CompareDisplayOptionsFontSize_Text", resourceCulture);

	internal static string CompareDisplayOptionsFontStyle_Text => ResourceManager.GetString("CompareDisplayOptionsFontStyle_Text", resourceCulture);

	internal static string CompareDisplayOptionsState_Text => ResourceManager.GetString("CompareDisplayOptionsState_Text", resourceCulture);

	internal static string CompareExecuteNotifiable_Text => ResourceManager.GetString("CompareExecuteNotifiable_Text", resourceCulture);

	internal static string CompareExecuteNotifiableExecutable_Text => ResourceManager.GetString("CompareExecuteNotifiableExecutable_Text", resourceCulture);

	internal static string CompareExecuteNotifiableParameters_Text => ResourceManager.GetString("CompareExecuteNotifiableParameters_Text", resourceCulture);

	internal static string CompareExpression_Text => ResourceManager.GetString("CompareExpression_Text", resourceCulture);

	internal static string CompareExpressionToCompareWith_Text => ResourceManager.GetString("CompareExpressionToCompareWith_Text", resourceCulture);

	internal static string CompareFileLimitCountRecords_Text => ResourceManager.GetString("CompareFileLimitCountRecords_Text", resourceCulture);

	internal static string CompareFileLimitMaxStorageSize_Text => ResourceManager.GetString("CompareFileLimitMaxStorageSize_Text", resourceCulture);

	internal static string CompareFileLimitNoLimit_Text => ResourceManager.GetString("CompareFileLimitNoLimit_Text", resourceCulture);

	internal static string CompareHysteresis_Text => ResourceManager.GetString("CompareHysteresis_Text", resourceCulture);

	internal static string CompareLimit_Text => ResourceManager.GetString("CompareLimit_Text", resourceCulture);

	internal static string CompareLowerBound_Text => ResourceManager.GetString("CompareLowerBound_Text", resourceCulture);

	internal static string CompareNo_Text => ResourceManager.GetString("CompareNo_Text", resourceCulture);

	internal static string CompareNone_Text => ResourceManager.GetString("CompareNone_Text", resourceCulture);

	internal static string CompareOperator_Text => ResourceManager.GetString("CompareOperator_Text", resourceCulture);

	internal static string CompareOperatorLowerBound_Text => ResourceManager.GetString("CompareOperatorLowerBound_Text", resourceCulture);

	internal static string CompareOperatorUpperBound_Text => ResourceManager.GetString("CompareOperatorUpperBound_Text", resourceCulture);

	internal static string CompareSize_Text => ResourceManager.GetString("CompareSize_Text", resourceCulture);

	internal static string CompareSubdirectory_Text => ResourceManager.GetString("CompareSubdirectory_Text", resourceCulture);

	internal static string CompareTextlist_Text => ResourceManager.GetString("CompareTextlist_Text", resourceCulture);

	internal static string CompareUnit_Text => ResourceManager.GetString("CompareUnit_Text", resourceCulture);

	internal static string CompareUpperBound_Text => ResourceManager.GetString("CompareUpperBound_Text", resourceCulture);

	internal static string CompareVariableNotifiable_Text => ResourceManager.GetString("CompareVariableNotifiable_Text", resourceCulture);

	internal static string CompareVariableNotifiableLValue_Text => ResourceManager.GetString("CompareVariableNotifiableLValue_Text", resourceCulture);

	internal static string CompareVariableNotifiableRValue_Text => ResourceManager.GetString("CompareVariableNotifiableRValue_Text", resourceCulture);

	internal static string CompareYes_Text => ResourceManager.GetString("CompareYes_Text", resourceCulture);

	internal static string ConfigurationIncomplete_Text => ResourceManager.GetString("ConfigurationIncomplete_Text", resourceCulture);

	internal static string DatabaseFileAlarmStorageObject_Name => ResourceManager.GetString("DatabaseFileAlarmStorageObject_Name", resourceCulture);

	internal static string DatabaseFileAlarmStorageObjectEditor_Description => ResourceManager.GetString("DatabaseFileAlarmStorageObjectEditor_Description", resourceCulture);

	internal static string DatabaseFileAlarmStorageTemplateObject_Name => ResourceManager.GetString("DatabaseFileAlarmStorageTemplateObject_Name", resourceCulture);

	internal static string DatabaseFileAlarmStorageTemplateObjectEditor_Description => ResourceManager.GetString("DatabaseFileAlarmStorageTemplateObjectEditor_Description", resourceCulture);

	internal static string DeleteAlarmNotificationTreeTableNodeAction_Description => ResourceManager.GetString("DeleteAlarmNotificationTreeTableNodeAction_Description", resourceCulture);

	internal static string DeleteAlarmTreeTableNodeAction_Description => ResourceManager.GetString("DeleteAlarmTreeTableNodeAction_Description", resourceCulture);

	internal static string DeleteUnusedText_Error => ResourceManager.GetString("DeleteUnusedText_Error", resourceCulture);

	internal static string DiffviewDeactivation_Text => ResourceManager.GetString("DiffviewDeactivation_Text", resourceCulture);

	internal static string DisplayModeTableAlarmState_Title => ResourceManager.GetString("DisplayModeTableAlarmState_Title", resourceCulture);

	internal static string DisplayModeTableBackgroundColor_Title => ResourceManager.GetString("DisplayModeTableBackgroundColor_Title", resourceCulture);

	internal static string DisplayModeTableBitmap_Title => ResourceManager.GetString("DisplayModeTableBitmap_Title", resourceCulture);

	internal static string DisplayModeTableFont_Title => ResourceManager.GetString("DisplayModeTableFont_Title", resourceCulture);

	internal static string DisplayModeTableTransparent_Title => ResourceManager.GetString("DisplayModeTableTransparent_Title", resourceCulture);

	internal static string DisplayModeTableTransparentColor_Title => ResourceManager.GetString("DisplayModeTableTransparentColor_Title", resourceCulture);

	internal static string ExecutableFiles_Filter_Exe => ResourceManager.GetString("ExecutableFiles_Filter_Exe", resourceCulture);

	internal static string ExportAlarmClassNotFound_Error => ResourceManager.GetString("ExportAlarmClassNotFound_Error", resourceCulture);

	internal static string ExportAlarmsCommandDescription => ResourceManager.GetString("ExportAlarmsCommandDescription", resourceCulture);

	internal static string ExportAlarmsCommandName => ResourceManager.GetString("ExportAlarmsCommandName", resourceCulture);

	internal static string ExportCompletedSuccessfully_Text => ResourceManager.GetString("ExportCompletedSuccessfully_Text", resourceCulture);

	internal static string ExportCompletedWithErrors_Text => ResourceManager.GetString("ExportCompletedWithErrors_Text", resourceCulture);

	internal static string ExportMessageCategory => ResourceManager.GetString("ExportMessageCategory", resourceCulture);

	internal static string ExportTextListNotFound_Error => ResourceManager.GetString("ExportTextListNotFound_Error", resourceCulture);

	internal static string ImportAlarmsAction_Description => ResourceManager.GetString("ImportAlarmsAction_Description", resourceCulture);

	internal static string ImportAlarmsCommandDescription => ResourceManager.GetString("ImportAlarmsCommandDescription", resourceCulture);

	internal static string ImportAlarmsCommandName => ResourceManager.GetString("ImportAlarmsCommandName", resourceCulture);

	internal static string ImportAlarmsPrompt_Text => ResourceManager.GetString("ImportAlarmsPrompt_Text", resourceCulture);

	internal static string ImportColumn_Text => ResourceManager.GetString("ImportColumn_Text", resourceCulture);

	internal static string ImportCompletedSuccessfully_Error => ResourceManager.GetString("ImportCompletedSuccessfully_Error", resourceCulture);

	internal static string ImportCompletedSuccessfully_Text => ResourceManager.GetString("ImportCompletedSuccessfully_Text", resourceCulture);

	internal static string ImportCompletedSuccessfully_Warning => ResourceManager.GetString("ImportCompletedSuccessfully_Warning", resourceCulture);

	internal static string ImportDuplicateAlarmID_Error => ResourceManager.GetString("ImportDuplicateAlarmID_Error", resourceCulture);

	internal static string ImportDuplicateLanguage_Error => ResourceManager.GetString("ImportDuplicateLanguage_Error", resourceCulture);

	internal static string ImportMessageCategory => ResourceManager.GetString("ImportMessageCategory", resourceCulture);

	internal static string ImportNoAlarmClassesAvailable_Error => ResourceManager.GetString("ImportNoAlarmClassesAvailable_Error", resourceCulture);

	internal static string ImportNoEditableAlarmgroupObject_Error => ResourceManager.GetString("ImportNoEditableAlarmgroupObject_Error", resourceCulture);

	internal static string ImportNoEditableTextListObject_Error => ResourceManager.GetString("ImportNoEditableTextListObject_Error", resourceCulture);

	internal static string ImportRequiredColumnMissing_Error => ResourceManager.GetString("ImportRequiredColumnMissing_Error", resourceCulture);

	internal static string ImportRow_Text => ResourceManager.GetString("ImportRow_Text", resourceCulture);

	internal static string ImportUnknownAlarmClass_Error => ResourceManager.GetString("ImportUnknownAlarmClass_Error", resourceCulture);

	internal static string ImportUnknownColumn_Error => ResourceManager.GetString("ImportUnknownColumn_Error", resourceCulture);

	internal static string ImportUnknownObservationType_Error => ResourceManager.GetString("ImportUnknownObservationType_Error", resourceCulture);

	internal static string ImportUnusedToken_Error => ResourceManager.GetString("ImportUnusedToken_Error", resourceCulture);

	internal static string ImportWrongColumnOrder_Error => ResourceManager.GetString("ImportWrongColumnOrder_Error", resourceCulture);

	internal static string ImportWrongColumnOrderAdditionalMessage_Error => ResourceManager.GetString("ImportWrongColumnOrderAdditionalMessage_Error", resourceCulture);

	internal static string InsertAlarmNotificationTreeTableNodeAction_Description => ResourceManager.GetString("InsertAlarmNotificationTreeTableNodeAction_Description", resourceCulture);

	internal static string InsertAlarmTreeTableNodeAction_Description => ResourceManager.GetString("InsertAlarmTreeTableNodeAction_Description", resourceCulture);

	internal static string InvalidAdditionalParameterPOUType_Error => ResourceManager.GetString("InvalidAdditionalParameterPOUType_Error", resourceCulture);

	internal static string InvalidAttributeSyntax_Error => ResourceManager.GetString("InvalidAttributeSyntax_Error", resourceCulture);

	internal static string InvalidExpression_Error => ResourceManager.GetString("InvalidExpression_Error", resourceCulture);

	internal static string InvalidID_Error => ResourceManager.GetString("InvalidID_Error", resourceCulture);

	internal static string MessageCategory_Text => ResourceManager.GetString("MessageCategory_Text", resourceCulture);

	internal static string NoAlarmClasses_Error => ResourceManager.GetString("NoAlarmClasses_Error", resourceCulture);

	internal static string NoFound_Text => ResourceManager.GetString("NoFound_Text", resourceCulture);

	internal static string NotAvailable_Text => ResourceManager.GetString("NotAvailable_Text", resourceCulture);

	internal static string NotificationTableAction_Label => ResourceManager.GetString("NotificationTableAction_Label", resourceCulture);

	internal static string NotificationTableDeactivate_Label => ResourceManager.GetString("NotificationTableDeactivate_Label", resourceCulture);

	internal static string NotificationTableDetails_Label => ResourceManager.GetString("NotificationTableDetails_Label", resourceCulture);

	internal static string PlaceholderAlarmDocumentation_Text => ResourceManager.GetString("PlaceholderAlarmDocumentation_Text", resourceCulture);

	internal static string PlaceholderCategory_Name => ResourceManager.GetString("PlaceholderCategory_Name", resourceCulture);

	internal static string PlaceholderStateDocumentation_Text => ResourceManager.GetString("PlaceholderStateDocumentation_Text", resourceCulture);

	internal static string PleaseEnterExpressionToAssign_Text => ResourceManager.GetString("PleaseEnterExpressionToAssign_Text", resourceCulture);

	internal static string PleaseEnterText_Text => ResourceManager.GetString("PleaseEnterText_Text", resourceCulture);

	internal static string PleaseSelect_Text => ResourceManager.GetString("PleaseSelect_Text", resourceCulture);

	internal static string ReferencedAlarmNotFound_Error => ResourceManager.GetString("ReferencedAlarmNotFound_Error", resourceCulture);

	internal static string RemoveLatchVarColumnCommandDescription => ResourceManager.GetString("RemoveLatchVarColumnCommandDescription", resourceCulture);

	internal static string RemoveLatchVarColumnCommandName => ResourceManager.GetString("RemoveLatchVarColumnCommandName", resourceCulture);

	internal static string RemoveLatchVariableAction_Description => ResourceManager.GetString("RemoveLatchVariableAction_Description", resourceCulture);

	internal static string RemoveMessageAction_Description => ResourceManager.GetString("RemoveMessageAction_Description", resourceCulture);

	internal static string RemoveMessageColumnCommandDescription => ResourceManager.GetString("RemoveMessageColumnCommandDescription", resourceCulture);

	internal static string RemoveMessageColumnCommandName => ResourceManager.GetString("RemoveMessageColumnCommandName", resourceCulture);

	internal static string SelectAtLeastOneTransistion_Error => ResourceManager.GetString("SelectAtLeastOneTransistion_Error", resourceCulture);

	internal static string SelectExecutable_Title => ResourceManager.GetString("SelectExecutable_Title", resourceCulture);

	internal static string TextListNotFound_Error => ResourceManager.GetString("TextListNotFound_Error", resourceCulture);

	internal static string TextListNotFound2_Error => ResourceManager.GetString("TextListNotFound2_Error", resourceCulture);

	internal static string TextListRowIDNotFound_Error => ResourceManager.GetString("TextListRowIDNotFound_Error", resourceCulture);

	internal static string TypeNotFound_Error => ResourceManager.GetString("TypeNotFound_Error", resourceCulture);

	internal static string UnsupportedType_Error => ResourceManager.GetString("UnsupportedType_Error", resourceCulture);

	[SuppressMessage("Microsoft.Performance", "CA1811:AvoidUncalledPrivateCode")]
	internal Strings()
	{
	}
}
