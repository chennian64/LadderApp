using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.Messages;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

[TypeGuid("{7003635C-E8D3-4184-8A1B-4442522A3F9E}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_group.htm")]
internal sealed class ExportAlarmsCommand : AbstractAlarmsCommand
{
	private static readonly string ALARM_EXPORT_FILE = "LastAlarmExportFile";

	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "exportAlarms" };

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.ExportAlarmsCommandDescription;

	public override string Name => Strings.ExportAlarmsCommandName;

	public override Icon SmallIcon => Utils.GetIcon("ExportAlarmsSmall");

	private static string LastAlarmExportFilePath
	{
		get
		{
			return AbstractAlarmsCommand.GetLastFilePath(ALARM_EXPORT_FILE);
		}
		set
		{
			AbstractAlarmsCommand.SetLastFilePath(ALARM_EXPORT_FILE, value);
		}
	}

	public override bool IsVisible(bool bContextMenu)
	{
		bool result = false;
		if (bContextMenu && APEnvironment.Engine.Frame != null && APEnvironment.Engine.Frame.EditorViewInFront != null && APEnvironment.Engine.Frame.EditorViewInFront == APEnvironment.Engine.Frame.ActiveView)
		{
			result = APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView;
		}
		return result;
	}

	public override void ExecuteBatch(string[] arguments)
	{
		string text = LastAlarmExportFilePath;
		if (!IsSyntacticallyValidPath(text))
		{
			text = null;
		}
		string filenameToExport = GetFilenameToExport(text);
		if (string.IsNullOrEmpty(filenameToExport))
		{
			return;
		}
		try
		{
			AlarmGroupObjectEditorController alarmGroupObjectEditorController = Utils.GetAlarmGroupObjectEditorController();
			if (alarmGroupObjectEditorController != null)
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectEditorController.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify != null)
				{
					((IObjectManager)APEnvironment.ObjectMgr).SetObject(((IObject)alarmGroupObjectToModify).MetaObject, true, (object)null);
				}
				alarmGroupObjectToModify = alarmGroupObjectEditorController.AlarmGroupObjectToRead;
				if (alarmGroupObjectToModify != null && Export(alarmGroupObjectToModify, filenameToExport))
				{
					LastAlarmExportFilePath = filenameToExport;
				}
			}
		}
		catch (Exception ex)
		{
			APEnvironment.MessageStorage.AddMessage(ExportMessageCategory.Singleton, (IMessage)(object)new AlarmExportMessage(ex.Message, (Severity)1));
		}
	}

	private void WriteToStreamWriter(StreamWriter sw, string stToken)
	{
		if (stToken != null)
		{
			sw.Write(stToken);
		}
		sw.Write(AbstractAlarmsCommand.DELIMITER);
	}

	private IExportColumn[] CreateHeader(ITextListObject textlist, int iCountLatchVariables, int iCountMessageColumns, out int iExportFormatMinorVersion)
	{
		iExportFormatMinorVersion = 0;
		List<IExportColumn> list = new List<IExportColumn>();
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.ID));
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.ObservationType));
		for (int i = 1; i <= 6; i++)
		{
			list.Add(ExportColumnFactory.Instance.CreateInstance(i));
		}
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.Deactivation));
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.Class));
		list.Add(ExportColumnFactory.Instance.CreateInstance(1, string.Empty));
		if (textlist != null)
		{
			ArrayList languages = textlist.Languages;
			foreach (string item in languages)
			{
				list.Add(ExportColumnFactory.Instance.CreateInstance(1, item));
			}
			if (2 <= iCountMessageColumns)
			{
				iExportFormatMinorVersion = 1;
				for (int j = 2; j <= iCountMessageColumns; j++)
				{
					list.Add(ExportColumnFactory.Instance.CreateInstance(j, ""));
					foreach (string item2 in languages)
					{
						list.Add(ExportColumnFactory.Instance.CreateInstance(j, item2));
					}
				}
			}
		}
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.MinPendingTime));
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.Latch1));
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.Latch2));
		if (2 < iCountLatchVariables)
		{
			iExportFormatMinorVersion = 1;
			EExportColumns eExportColumns = EExportColumns.Latch3;
			for (int k = 3; k <= iCountLatchVariables; k++)
			{
				list.Add(ExportColumnFactory.Instance.CreateInstance(eExportColumns));
				eExportColumns++;
			}
		}
		list.Add(ExportColumnFactory.Instance.CreateInstance(EExportColumns.HigherPrioAlarm));
		return list.ToArray();
	}

	internal bool Export(IAlarmGroupObject alarmgroup, string stFilePath)
	{
		//IL_0111: Unknown result type (might be due to invalid IL or missing references)
		//IL_0116: Unknown result type (might be due to invalid IL or missing references)
		bool flag = true;
		IAlarm[] alarms = alarmgroup.Alarms;
		APEnvironment.MessageStorage.ClearMessages(ExportMessageCategory.Singleton);
		ITextListObject val = null;
		try
		{
			val = alarmgroup.TextList;
		}
		catch (TextListNotFoundException)
		{
			flag = false;
			APEnvironment.MessageStorage.AddMessage(ExportMessageCategory.Singleton, (IMessage)(object)new AlarmExportMessage(Strings.ExportTextListNotFound_Error, (Severity)2));
		}
		try
		{
			using AuthFileStream stream = AuthFile.OpenWrite(stFilePath);
			using StreamWriter streamWriter = new StreamWriter(stream, Encoding.Unicode);
			IAlarm3 val3 = null;
			int iExportFormatMinorVersion = 0;
			int iCountLatchVariables = 2;
			int iCountMessageColumns = 1;
			if (alarms != null && alarms.Length != 0)
			{
				IAlarmColumnLookup2 alarmColumnLookup = Utils.GetAlarmColumnLookup(alarms[0]);
				iCountLatchVariables = alarmColumnLookup.CountLatchVariables;
				iCountMessageColumns = alarmColumnLookup.CountMessageColumns;
			}
			IExportColumn[] array = CreateHeader(val, iCountLatchVariables, iCountMessageColumns, out iExportFormatMinorVersion);
			streamWriter.Write($"#Version: 1.0.0.{iExportFormatMinorVersion}\r\n");
			for (int i = 0; i < array.Length; i++)
			{
				if (0 < i)
				{
					streamWriter.Write(AbstractAlarmsCommand.DELIMITER);
				}
				streamWriter.Write(array[i].ColumnHeader);
			}
			streamWriter.Write("\r\n");
			if (alarms != null)
			{
				for (int j = 0; j < alarms.Length; j++)
				{
					WriteToStreamWriter(streamWriter, alarms[j].ID);
					ObservationType type = alarms[j].ObservationType.Type;
					WriteToStreamWriter(streamWriter, ((object)(ObservationType)(ref type)).ToString());
					IObservationType observationType = alarms[j].ObservationType;
					ISupportSimpleCsvExport val4 = (ISupportSimpleCsvExport)(object)((observationType is ISupportSimpleCsvExport) ? observationType : null);
					if (val4 == null)
					{
						for (int k = 0; k < 6; k++)
						{
							streamWriter.Write(AbstractAlarmsCommand.ERROR_TOKEN);
							streamWriter.Write(AbstractAlarmsCommand.DELIMITER);
						}
						flag = false;
						APEnvironment.MessageStorage.AddMessage(ExportMessageCategory.Singleton, (IMessage)(object)new AlarmExportMessage(((object)alarms[j].ObservationType).ToString() + " does not implement ISupportSimpleCsvExport", (Severity)2));
					}
					else
					{
						string csvSnippet = val4.GetCsvSnippet(AbstractAlarmsCommand.DELIMITER, 6);
						WriteToStreamWriter(streamWriter, csvSnippet);
					}
					WriteToStreamWriter(streamWriter, alarms[j].Deactivation);
					string text = null;
					try
					{
						text = ((IObject)alarms[j].GetAlarmClass(APEnvironment.Engine.Projects.PrimaryProject.Handle)).MetaObject.Name;
					}
					catch (AlarmClassNotFoundException)
					{
						text = AbstractAlarmsCommand.ERROR_TOKEN;
						flag = false;
						APEnvironment.MessageStorage.AddMessage(ExportMessageCategory.Singleton, (IMessage)(object)new AlarmExportMessage(string.Format(Strings.ExportAlarmClassNotFound_Error, alarms[j].ID), (Severity)2));
					}
					WriteToStreamWriter(streamWriter, text);
					if (val == null)
					{
						WriteToStreamWriter(streamWriter, AbstractAlarmsCommand.ERROR_TOKEN);
					}
					else
					{
						string textFromID = val.GetTextFromID(alarms[j].ID, string.Empty);
						WriteToStreamWriter(streamWriter, textFromID);
						ArrayList languages = val.Languages;
						foreach (string item in languages)
						{
							string textFromID2 = val.GetTextFromID(alarms[j].ID, item);
							WriteToStreamWriter(streamWriter, textFromID2);
						}
						IAlarm obj = alarms[j];
						val3 = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
						if (val3 != null && 1 < val3.CountMessages)
						{
							for (int l = 2; l <= val3.CountMessages; l++)
							{
								textFromID = string.Empty;
								string messageID = val3.GetMessageID(l);
								if (!string.IsNullOrEmpty(messageID))
								{
									textFromID = val.GetTextFromID(messageID, string.Empty);
								}
								WriteToStreamWriter(streamWriter, textFromID);
								foreach (string item2 in languages)
								{
									string stToken = string.Empty;
									if (!string.IsNullOrEmpty(messageID))
									{
										stToken = val.GetTextFromID(messageID, item2);
									}
									WriteToStreamWriter(streamWriter, stToken);
								}
							}
						}
					}
					WriteToStreamWriter(streamWriter, alarms[j].MinPendingTime);
					WriteToStreamWriter(streamWriter, alarms[j].LatchVariable1);
					WriteToStreamWriter(streamWriter, alarms[j].LatchVariable2);
					IAlarm obj2 = alarms[j];
					val3 = (IAlarm3)(object)((obj2 is IAlarm3) ? obj2 : null);
					if (val3 != null && 2 < val3.CountLatchVariables)
					{
						for (int m = 3; m <= val3.CountLatchVariables; m++)
						{
							WriteToStreamWriter(streamWriter, val3.GetLatchVariable(m));
						}
					}
					string higherPrioAlarm = alarms[j].HigherPrioAlarm;
					if (higherPrioAlarm != null)
					{
						streamWriter.Write(higherPrioAlarm);
					}
					streamWriter.Write("\r\n");
				}
			}
		}
		catch (Exception ex)
		{
			APEnvironment.MessageStorage.AddMessage(ExportMessageCategory.Singleton, (IMessage)(object)new AlarmExportMessage(ex.Message, (Severity)1));
			flag = false;
		}
		finally
		{
			string stMessage = (flag ? Strings.ExportCompletedSuccessfully_Text : Strings.ExportCompletedWithErrors_Text);
			APEnvironment.MessageStorage.AddMessage(ExportMessageCategory.Singleton, (IMessage)(object)new AlarmExportMessage(stMessage, (Severity)8));
		}
		return flag;
	}

	private string GetFilenameToExport(string stLastFilePath)
	{
		string result = null;
		using (SaveFileDialog saveFileDialog = new SaveFileDialog())
		{
			saveFileDialog.Filter = Strings.AlarmExImportFileFilterCsv_Text;
			saveFileDialog.Title = Strings.AlarmExportTitle_Text;
			saveFileDialog.DefaultExt = "csv";
			saveFileDialog.CheckFileExists = false;
			if (stLastFilePath == null)
			{
				saveFileDialog.InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
			}
			else if (Path.GetExtension(stLastFilePath) == ".csv")
			{
				saveFileDialog.FileName = stLastFilePath;
			}
			else
			{
				saveFileDialog.InitialDirectory = Path.GetDirectoryName(stLastFilePath);
			}
			if (DialogResult.OK == saveFileDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm))
			{
				result = saveFileDialog.FileName;
			}
		}
		return result;
	}
}
