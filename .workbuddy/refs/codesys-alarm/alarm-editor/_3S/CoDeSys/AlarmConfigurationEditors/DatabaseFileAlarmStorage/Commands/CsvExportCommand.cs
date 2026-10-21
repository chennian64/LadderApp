using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;
using _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export;
using _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Service;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Controls.Common;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Commands;

[TypeGuid("{38716407-76E2-4154-B993-0275057CD204}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_obj_alarm_storage.htm")]
internal sealed class CsvExportCommand : AbstractContextMenuCommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "AlarmStorageCsvExport" };

	private const int PARAM_APPLICATION = 0;

	private const int PARAM_FILEPATH = 1;

	private const int PARAM_RANGE = 2;

	private const int PARAM_LANGUAGE = 3;

	private const int PARAM_SORTING = 4;

	private const int PARAM_EXPORT_FORMAT = 5;

	private const int PARAM_SEPARATOR = 6;

	private const int PARAM_REAL_FORMAT = 7;

	private const int PARAM_DATE_FORMAT = 8;

	private const int PARAM_TIME_FORMAT = 9;

	private const int PARAM_LOCALTIME = 10;

	internal const ushort COMMAND_GET_ALARMS3 = 132;

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.AlarmStorageCsvExportCommandDescription;

	public override string Name => Strings.AlarmStorageCsvExportCommandName;

	public override Icon SmallIcon => Utils.GetIcon("AlarmStorageCsvExportSmall");

	internal static string DefaultSeparator => CultureInfo.CurrentCulture.TextInfo.ListSeparator;

	internal static string DefaultRealFormat => "%.1f";

	internal static string DefaultDateFormat => CultureInfo.CurrentCulture.DateTimeFormat.ShortDatePattern;

	internal static string DefaultTimeFormat => CultureInfo.CurrentCulture.DateTimeFormat.LongTimePattern + ":ms";

	private IMetaObjectStub FindApplication(string stQualifiedApplicationName)
	{
		foreach (IMetaObjectStub allMetaObjectStub in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllMetaObjectStubs(APEnvironment.Engine.Projects.PrimaryProject.Handle, typeof(IApplicationObject)))
		{
			if (stQualifiedApplicationName.Equals(APEnvironment.ObjectMgrUtilities.GetFullApplicationName(allMetaObjectStub)))
			{
				return allMetaObjectStub;
			}
		}
		return null;
	}

	private IMetaObjectStub GetSelectedOnlineAlarmStorageObject(out IMetaObjectStub mosOnlineApplication)
	{
		mosOnlineApplication = null;
		IMetaObjectStub val = null;
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		if (primaryProject != null && primaryProject.SelectedSVNodes != null && 1 == primaryProject.SelectedSVNodes.Length)
		{
			val = primaryProject.SelectedSVNodes[0].GetMetaObjectStub();
			if (typeof(IDatabaseFileAlarmStorageObject).IsAssignableFrom(val.ObjectType))
			{
				mosOnlineApplication = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(val.ProjectHandle, val.ObjectGuid, typeof(IApplicationObject));
				if (mosOnlineApplication == null)
				{
					val = null;
				}
				else if (APEnvironment.OnlineMgr.GetApplication(mosOnlineApplication.ObjectGuid).OnlineDevice == null)
				{
					val = null;
					mosOnlineApplication = null;
				}
			}
			else
			{
				val = null;
			}
		}
		return val;
	}

	private void ValidateParameters(string[] arguments)
	{
		if (arguments == null || (4 != arguments.Length && 7 != arguments.Length && 11 != arguments.Length))
		{
			throw new ArgumentException(Strings.AlarmStorageExportWrongParamCount_Error);
		}
		for (int i = 0; i < arguments.Length; i++)
		{
			if (arguments[i] == null)
			{
				throw new ArgumentException(string.Format(Strings.AlarmStorageExportWrongParamCount_Error, i));
			}
		}
		if (string.IsNullOrEmpty(arguments[0]))
		{
			throw new ArgumentException(Strings.AlarmStorageExportNoApplication_Error);
		}
		if (string.IsNullOrEmpty(arguments[1]))
		{
			throw new ArgumentException(Strings.AlarmStorageExportNoFilePath_Error);
		}
		if (4 <= arguments.Length)
		{
			if (!"asc".Equals(arguments[4]) && !"desc".Equals(arguments[4]))
			{
				throw new ArgumentException(Strings.AlarmStorageExportInvalidSorting_Error);
			}
			if (!"formatted".Equals(arguments[5]) && !"raw".Equals(arguments[5]))
			{
				throw new ArgumentException(Strings.AlarmStorageExportInvalidExportFormat_Error);
			}
			if (!string.Empty.Equals(arguments[10]) && !"UTC".Equals(arguments[10]))
			{
				throw new ArgumentException(string.Format(Strings.AlarmStorageExportInvalidLocalTime_Error, string.Empty, "UTC"));
			}
		}
	}

	private void GetTimestamps(string stRangeParameter, out long lTimestampFrom, out long lTimestampTo)
	{
		lTimestampFrom = 0L;
		lTimestampTo = 0L;
		string[] array = stRangeParameter.Split('-');
		if (2 == array.Length)
		{
			string text = null;
			try
			{
				text = array[0].Replace(".", "-");
				lTimestampFrom = AlarmStorageExportConfigModel.StringToTimestamp(text);
				text = array[1].Replace(".", "-");
				lTimestampTo = AlarmStorageExportConfigModel.StringToTimestamp(text);
				return;
			}
			catch
			{
				throw new ArgumentException(string.Format(Strings.AlarmStorageExportInvalidTimestamp_Error, text));
			}
		}
		throw new ArgumentException(string.Format(Strings.AlarmStorageExportInvalidTimestampRange_Error, stRangeParameter));
	}

	public override bool IsVisible(bool bContextMenu)
	{
		IMetaObjectStub mosOnlineApplication = null;
		if (bContextMenu)
		{
			return GetSelectedOnlineAlarmStorageObject(out mosOnlineApplication) != null;
		}
		return false;
	}

	public override void ExecuteBatch(string[] arguments)
	{
		if (arguments == null || arguments.Length == 0)
		{
			return;
		}
		ValidateParameters(arguments);
		string stFilePath = arguments[1];
		string stDelimiter = CultureInfo.CurrentCulture.TextInfo.ListSeparator;
		string stLanguage = arguments[3];
		bool bReadAscending = true;
		bool flag = true;
		string stRealFormat = DefaultRealFormat;
		string stDateFormat = DefaultDateFormat;
		string stTimeFormat = DefaultTimeFormat;
		bool bLocaltime = true;
		short sMaxRowsToRead = 20;
		IMetaObjectStub val = FindApplication(arguments[0]);
		if (val == null)
		{
			throw new ArgumentException(string.Format(Strings.AlarmStorageExportUnknownApplication_Error, arguments[0]));
		}
		IOnlineDevice onlineDevice = APEnvironment.OnlineMgr.GetApplication(val.ObjectGuid).OnlineDevice;
		if (onlineDevice == null)
		{
			throw new ArgumentException(string.Format(Strings.AlarmStorageExportApplicationNotOnline_Error, arguments[0]));
		}
		AlarmStorageServiceClient alarmStorageServiceClient = new AlarmStorageServiceClient();
		alarmStorageServiceClient.Initialize(onlineDevice, val);
		long lTimestampFrom = 0L;
		long lTimestampTo = 0L;
		if (string.IsNullOrEmpty(arguments[2]))
		{
			lTimestampFrom = 100000000000000000L;
			lTimestampTo = 200000000000000000L;
		}
		else
		{
			GetTimestamps(arguments[2], out lTimestampFrom, out lTimestampTo);
		}
		if (4 < arguments.Length)
		{
			bReadAscending = "asc".Equals(arguments[4]);
		}
		if (5 < arguments.Length)
		{
			flag = "formatted".Equals(arguments[5]);
		}
		if (6 < arguments.Length && IsValidSeparator(arguments[6]))
		{
			stDelimiter = arguments[6];
		}
		if (7 < arguments.Length && !string.IsNullOrEmpty(arguments[7]))
		{
			stRealFormat = arguments[7];
		}
		if (8 < arguments.Length && !string.IsNullOrEmpty(arguments[8]))
		{
			stDateFormat = arguments[8];
		}
		if (9 < arguments.Length && !string.IsNullOrEmpty(arguments[9]))
		{
			stTimeFormat = arguments[9];
		}
		if (10 < arguments.Length)
		{
			bLocaltime = string.IsNullOrEmpty(arguments[10]);
		}
		IAlarmStorageServiceClientConsumer alarmStorageServiceClientConsumer = null;
		IProgressCallback val2 = null;
		bool flag2 = false;
		bool flag3 = false;
		int iEffectiveNumberOfRowsRead = 0;
		int num = 0;
		try
		{
			alarmStorageServiceClientConsumer = ((!flag) ? ((AbstractCsvFileWriter)new CsvRawFileWriter(stFilePath, stDelimiter, val)) : ((AbstractCsvFileWriter)new CsvFormattedFileWriter(stFilePath, stDelimiter, val, stRealFormat, stDateFormat, stTimeFormat, stLanguage, bLocaltime)));
			val2 = APEnvironment.Engine.StartLengthyOperation();
			val2.Abortable = true;
			val2.NextTask(Strings.AlarmStorageExportProgressReading_Text, -1, Strings.AlarmStorageExportProgressRows_Text);
			bool flag4 = alarmStorageServiceClient.Read(lTimestampFrom, lTimestampTo, bReadAscending, sMaxRowsToRead, alarmStorageServiceClientConsumer, out iEffectiveNumberOfRowsRead);
			num += iEffectiveNumberOfRowsRead;
			val2.TaskProgress(string.Format(Strings.AlarmStorageExportProgressRowsRead_Text, num));
			while (flag4 && !flag3)
			{
				flag4 = alarmStorageServiceClient.ContinueReading(lTimestampFrom, lTimestampTo, bReadAscending, sMaxRowsToRead, alarmStorageServiceClientConsumer, out iEffectiveNumberOfRowsRead);
				num += iEffectiveNumberOfRowsRead;
				val2.TaskProgress(string.Format(Strings.AlarmStorageExportProgressRowsRead_Text, num));
				flag3 = val2.Aborting;
			}
		}
		catch
		{
			flag2 = true;
			throw;
		}
		finally
		{
			if (val2 != null)
			{
				val2.Finish();
			}
			alarmStorageServiceClientConsumer?.Cleanup();
			if (!flag2)
			{
				if (flag3)
				{
					APEnvironment.MessageService.Information(string.Format(Strings.AlarmStorageExportAborted_Message, num), "AlarmStorageExportAborted_Message", new object[0]);
				}
				else
				{
					APEnvironment.MessageService.Information(string.Format(Strings.AlarmStorageExportCompletedSuccessfully_Message, num), "AlarmStorageExportCompletedSuccessfully_Message", new object[0]);
				}
			}
		}
	}

	public override string[] CreateBatchArguments()
	{
		List<string> list = new List<string>();
		IMetaObjectStub mosOnlineApplication = null;
		if (GetSelectedOnlineAlarmStorageObject(out mosOnlineApplication) != null)
		{
			IOnlineDevice onlineDevice = APEnvironment.OnlineMgr.GetApplication(mosOnlineApplication.ObjectGuid).OnlineDevice;
			Guid stateGuid = new Guid("{C8C304C3-7556-4AF7-B493-D441FDC7A90C}");
			AlarmStorageExportConfigDialog alarmStorageExportConfigDialog = new AlarmStorageExportConfigDialog(onlineDevice, mosOnlineApplication);
			DialogHelper.RestoreStateWithPosition(alarmStorageExportConfigDialog, stateGuid);
			if (DialogResult.OK == alarmStorageExportConfigDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm))
			{
				DialogHelper.StoreState(alarmStorageExportConfigDialog, stateGuid);
				AlarmStorageExportConfigModel model = alarmStorageExportConfigDialog.Model;
				list.Add(APEnvironment.ObjectMgrUtilities.GetFullApplicationName(mosOnlineApplication));
				list.Add(model.ExportFile);
				if (model.ExportAll)
				{
					list.Add(string.Empty);
				}
				else
				{
					string arg = AlarmStorageExportConfigModel.TimestampToString(model.TimestampFrom);
					string arg2 = AlarmStorageExportConfigModel.TimestampToString(model.TimestampTo);
					string item = $"{arg}-{arg2}";
					list.Add(item);
				}
				list.Add(model.Language);
				list.Add(model.Ascending ? "asc" : "desc");
				list.Add(model.FormattedOutput ? "formatted" : "raw");
				list.Add(model.Separator);
				list.Add(model.RealFormat);
				list.Add(model.DateFormat);
				list.Add(model.TimeFormat);
				list.Add(model.LocalTime ? string.Empty : "UTC");
			}
		}
		return list.ToArray();
	}

	internal static bool IsValidSeparator(string stSeparator)
	{
		if (!";".Equals(stSeparator) && !",".Equals(stSeparator))
		{
			return "\t".Equals(stSeparator);
		}
		return true;
	}
}
