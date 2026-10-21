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
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

[TypeGuid("{1714CCD5-ECCB-4DCC-B9A5-F2619B03BB06}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_group.htm")]
internal sealed class ImportAlarmsCommand : AbstractAlarmsCommand
{
	private static readonly string ALARM_IMPORT_FILE = "LastAlarmImportFile";

	private static int UNDEFINED = -1;

	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "importAlarms" };

	internal static Guid Guid => Utils.GetTypeGuid(typeof(ImportAlarmsCommand));

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.ImportAlarmsCommandDescription;

	public override string Name => Strings.ImportAlarmsCommandName;

	public override Icon SmallIcon => Utils.GetIcon("ImportAlarmsSmall");

	private static string LastAlarmImportFilePath
	{
		get
		{
			return AbstractAlarmsCommand.GetLastFilePath(ALARM_IMPORT_FILE);
		}
		set
		{
			AbstractAlarmsCommand.SetLastFilePath(ALARM_IMPORT_FILE, value);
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
		string text = LastAlarmImportFilePath;
		if (!IsSyntacticallyValidPath(text))
		{
			text = null;
		}
		string filenameToImport = GetFilenameToImport(text);
		if (string.IsNullOrEmpty(filenameToImport))
		{
			return;
		}
		try
		{
			if (APEnvironment.Engine.Frame == null || APEnvironment.Engine.Frame.EditorViewInFront == null || !(APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView))
			{
				return;
			}
			AlarmGroupObjectEditorController controller = ((AlarmGroupObjectEditorView)(object)APEnvironment.Engine.Frame.EditorViewInFront).GetController();
			if (controller == null)
			{
				return;
			}
			IAlarm[] alarms = null;
			ITextListObject textlist = null;
			if (Import(filenameToImport, controller.AlarmClasses, out alarms, out textlist))
			{
				if (alarms != null && textlist != null)
				{
					StringBuilder stringBuilder = new StringBuilder();
					StringWriter stringWriter = new StringWriter(stringBuilder);
					textlist.Dump((TextWriter)stringWriter);
					string stNewTextListContent = stringBuilder.ToString();
					controller.ImportAlarms(alarms, stNewTextListContent);
				}
				LastAlarmImportFilePath = filenameToImport;
			}
		}
		catch (Exception ex)
		{
			APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(ex.Message, (Severity)1, UNDEFINED, UNDEFINED));
		}
	}

	internal bool Import(string stFilePath, IAlarmClassObject[] alarmClasses, out IAlarm[] alarms, out ITextListObject textlist)
	{
		//IL_0b36: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b3b: Invalid comparison between I4 and Unknown
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_06ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_06cf: Invalid comparison between I4 and Unknown
		//IL_06d6: Unknown result type (might be due to invalid IL or missing references)
		//IL_06db: Invalid comparison between I4 and Unknown
		alarms = null;
		textlist = null;
		bool flag = true;
		ITextListObject3 val = null;
		APEnvironment.MessageStorage.ClearMessages(ImportMessageCategory.Singleton);
		bool flag2 = false;
		bool flag3 = false;
		try
		{
			using AuthFileStream stream = new AuthFileStream(stFilePath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
			using StreamReader streamReader = new StreamReader(stream, detectEncodingFromByteOrderMarks: true);
			string[] separator = new string[1] { AbstractAlarmsCommand.DELIMITER };
			int num = 0;
			int num2 = 0;
			IExportColumn[] array = null;
			int num3 = 2;
			int num4 = 1;
			IObservationType[] supportedInstances = APEnvironment.CreateObservationTypeFactory().SupportedInstances;
			Dictionary<string, IObservationType> dictionary = new Dictionary<string, IObservationType>();
			IObservationType[] array2 = supportedInstances;
			foreach (IObservationType val2 in array2)
			{
				ObservationType type = val2.Type;
				dictionary.Add(((object)(ObservationType)(ref type)).ToString(), val2);
			}
			Dictionary<string, IAlarmClassObject> dictionary2 = new Dictionary<string, IAlarmClassObject>();
			if (alarmClasses == null)
			{
				flag3 = true;
				APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(Strings.ImportNoAlarmClassesAvailable_Error, (Severity)2, UNDEFINED, UNDEFINED));
			}
			else
			{
				for (int j = 0; j < alarmClasses.Length; j++)
				{
					dictionary2.Add(((IObject)alarmClasses[j]).MetaObject.Name, alarmClasses[j]);
				}
			}
			Dictionary<string, object> dictionary3 = new Dictionary<string, object>();
			Dictionary<string, int> dictionary4 = new Dictionary<string, int>();
			int value = 0;
			ITextListRow val3 = null;
			ITextListRow[] array3 = null;
			int num5 = -1;
			List<IAlarm> list = new List<IAlarm>();
			bool flag4 = false;
			string text = null;
			IAlarm val4 = null;
			do
			{
				text = streamReader.ReadLine();
				if (!string.IsNullOrEmpty(text) && !text.StartsWith("#"))
				{
					string[] array4 = text.Split(separator, StringSplitOptions.None);
					if (num == 0)
					{
						List<IExportColumn> list2 = new List<IExportColumn>();
						textlist = APEnvironment.CreateTextListObject();
						ITextListObject obj = textlist;
						val = (ITextListObject3)(object)((obj is ITextListObject3) ? obj : null);
						int num6 = -1;
						int num7 = -1;
						Dictionary<int, MessageColumnOrderCheck> dictionary5 = new Dictionary<int, MessageColumnOrderCheck>();
						for (int k = 0; k < array4.Length; k++)
						{
							IExportColumn exportColumn = ExportColumnFactory.Instance.CreateInstance(array4[k], 6);
							if (exportColumn.ColumnType == EExportColumns.Undefined)
							{
								object data = exportColumn.Data;
								string arg = null;
								if (data != null)
								{
									arg = data.ToString();
								}
								flag3 = true;
								APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportUnknownColumn_Error, arg), (Severity)2, num2, k));
								continue;
							}
							list2.Add(exportColumn);
							string text2 = null;
							switch (exportColumn.ColumnType)
							{
							case EExportColumns.Message:
								text2 = (exportColumn.Data as MessageSpecification).Language;
								if (!string.IsNullOrEmpty(text2))
								{
									if (dictionary4.ContainsKey(text2))
									{
										flag3 = true;
										APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportDuplicateLanguage_Error, text2), (Severity)2, num2, k));
									}
									else
									{
										dictionary4.Add(text2, value);
										textlist.AddLanguage(text2);
										value++;
									}
								}
								continue;
							case EExportColumns.ObservationType:
								num6 = k;
								continue;
							case EExportColumns.Details:
								num7 = k;
								continue;
							}
							if (EExportColumns.Message2 <= exportColumn.ColumnType && exportColumn.ColumnType <= EExportColumns.Message10)
							{
								MessageSpecification obj2 = exportColumn.Data as MessageSpecification;
								text2 = obj2.Language;
								int whichMessage = obj2.WhichMessage;
								MessageColumnOrderCheck value2 = null;
								if (!dictionary5.TryGetValue(whichMessage, out value2))
								{
									value2 = new MessageColumnOrderCheck(whichMessage);
									dictionary5.Add(whichMessage, value2);
								}
								if ("".Equals(text2))
								{
									value2.SetDefaultLanguagePosition(k);
								}
								else
								{
									value2.SetLanguagePosition(k);
								}
							}
						}
						if (num6 < 0)
						{
							flag3 = true;
							flag4 = true;
							APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportRequiredColumnMissing_Error, EExportColumns.ObservationType.ToString()), (Severity)2, num2, UNDEFINED));
						}
						if (num7 < 0)
						{
							flag3 = true;
							flag4 = true;
							APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportRequiredColumnMissing_Error, EExportColumns.Details.ToString()), (Severity)2, num2, UNDEFINED));
						}
						if (0 <= num6 && 0 <= num7 && num7 < num6)
						{
							flag3 = true;
							flag4 = true;
							APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportWrongColumnOrder_Error, EExportColumns.ObservationType.ToString(), EExportColumns.Details.ToString()), (Severity)2, num2, UNDEFINED));
						}
						array = list2.ToArray();
						for (int l = 0; l < array.Length; l++)
						{
							if (EExportColumns.Latch3 <= array[l].ColumnType && array[l].ColumnType <= EExportColumns.Latch10)
							{
								int val5 = (int)(3 + array[l].ColumnType - 11);
								num3 = Math.Max(num3, val5);
							}
							else if (EExportColumns.Message2 <= array[l].ColumnType && array[l].ColumnType <= EExportColumns.Message10)
							{
								int val6 = (int)(2 + array[l].ColumnType - 19);
								num4 = Math.Max(num4, val6);
							}
						}
						foreach (MessageColumnOrderCheck value5 in dictionary5.Values)
						{
							if (!value5.IsValid)
							{
								flag3 = true;
								flag4 = true;
								APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportWrongColumnOrderAdditionalMessage_Error, value5.WhichMessage), (Severity)2, num2, value5.DefaultLanguagePosition));
							}
						}
					}
					else
					{
						if (val4 != null && val4.ObservationType == null)
						{
							val4.ObservationType = (IObservationType)(object)new UndefinedObservationType("???");
						}
						val4 = APEnvironment.CreateAlarm();
						IAlarm3 val7 = (IAlarm3)(object)((val4 is IAlarm3) ? val4 : null);
						list.Add(val4);
						if (val7 != null)
						{
							if (2 < num3)
							{
								for (int m = 3; m <= num3; m++)
								{
									val7.AddLatchVariable();
								}
							}
							if (1 < num4)
							{
								for (int n = 2; n <= num4; n++)
								{
									val7.AddMessage();
								}
							}
						}
						IObservationType value3 = null;
						int num9;
						for (int num8 = 0; num8 < array4.Length; num8 += num9)
						{
							num9 = 1;
							if (num8 < array.Length)
							{
								switch (array[num8].ColumnType)
								{
								case EExportColumns.Class:
								{
									IAlarmClassObject value4 = null;
									if (dictionary2.TryGetValue(array4[num8], out value4))
									{
										val4.SetAlarmClass(value4);
										continue;
									}
									flag3 = true;
									APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportUnknownAlarmClass_Error, array4[num8]), (Severity)2, num2, num8));
									continue;
								}
								case EExportColumns.Deactivation:
									val4.Deactivation = array4[num8];
									continue;
								case EExportColumns.Details:
								{
									int num11 = num8;
									int num12 = 0;
									num12 = ((num11 + 6 >= array4.Length) ? (array4.Length - num11) : 6);
									string[] array5 = new string[num12];
									Array.Copy(array4, num11, array5, 0, num12);
									num9 = num12;
									IObservationType observationType = val4.ObservationType;
									ISupportSimpleCsvImport val8 = (ISupportSimpleCsvImport)(object)((observationType is ISupportSimpleCsvImport) ? observationType : null);
									if (value3 == null)
									{
										continue;
									}
									ICollection<IMessage> collection = val8.FillFromCsv(array5, num2, num11);
									if (collection == null)
									{
										continue;
									}
									foreach (IMessage item in collection)
									{
										APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, item);
										if (4 == (int)item.Severity)
										{
											flag2 = true;
										}
										if (2 == (int)item.Severity)
										{
											flag3 = true;
										}
									}
									continue;
								}
								case EExportColumns.HigherPrioAlarm:
									val4.HigherPrioAlarm = array4[num8];
									continue;
								case EExportColumns.ID:
									if (dictionary3.ContainsKey(array4[num8]))
									{
										flag3 = true;
										APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportDuplicateAlarmID_Error, array4[num8]), (Severity)2, num2, num8));
										val3 = null;
										continue;
									}
									if (!Utils.IsValidAlarmID(array4[num8]))
									{
										flag3 = true;
										APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.InvalidID_Error, array4[num8]), (Severity)2, num2, num8));
									}
									val4.ID = array4[num8];
									dictionary3.Add(array4[num8], null);
									textlist.AddEmptyRow();
									num5++;
									val3 = textlist.GetTextListRowAt(num5);
									val3.ID = array4[num8];
									if (1 < num4 && val7 != null)
									{
										array3 = (ITextListRow[])(object)new ITextListRow[num4 - 1];
										for (int num10 = 2; num10 <= num4; num10++)
										{
											string additionalTextID = Utils.GetAdditionalTextID((IAlarm)(object)val7, num10);
											textlist.AddEmptyRow();
											num5++;
											array3[num10 - 2] = textlist.GetTextListRowAt(num5);
											array3[num10 - 2].ID = additionalTextID;
											val7.SetMessageID(num10, additionalTextID);
										}
									}
									continue;
								case EExportColumns.Latch1:
									val4.LatchVariable1 = array4[num8];
									continue;
								case EExportColumns.Latch2:
									val4.LatchVariable2 = array4[num8];
									continue;
								case EExportColumns.Message:
								{
									if (val3 == null)
									{
										continue;
									}
									string language = (array[num8].Data as MessageSpecification).Language;
									if (string.IsNullOrEmpty(language))
									{
										val3.Default = array4[num8];
										continue;
									}
									ArrayList languageTexts = val3.LanguageTexts;
									if (dictionary4.TryGetValue(language, out value))
									{
										languageTexts[value] = array4[num8];
									}
									continue;
								}
								case EExportColumns.MinPendingTime:
									val4.MinPendingTime = array4[num8];
									continue;
								case EExportColumns.ObservationType:
									if (dictionary.TryGetValue(array4[num8], out value3))
									{
										value3 = (val4.ObservationType = value3.NewInstance);
										if (!(value3 is ISupportSimpleCsvImport))
										{
											flag3 = true;
											APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage($"Class {((object)value3).ToString()} does not implement ISupportSimpleCsvImport", (Severity)2, num2, num8));
										}
									}
									else
									{
										flag3 = true;
										APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportUnknownObservationType_Error, array4[num8]), (Severity)2, num2, num8));
										val4.ObservationType = (IObservationType)(object)new UndefinedObservationType(array4[num8]);
									}
									continue;
								}
								if (val7 == null || val == null)
								{
									continue;
								}
								if (EExportColumns.Latch3 <= array[num8].ColumnType && array[num8].ColumnType <= EExportColumns.Latch10)
								{
									int num13 = (int)(3 + array[num8].ColumnType - 11);
									val7.SetLatchVariable(num13, array4[num8]);
									continue;
								}
								if (EExportColumns.Message2 > array[num8].ColumnType || array[num8].ColumnType > EExportColumns.Message10)
								{
									continue;
								}
								MessageSpecification obj3 = array[num8].Data as MessageSpecification;
								string language2 = obj3.Language;
								int num14 = obj3.WhichMessage - 2;
								ITextListRow val9 = null;
								if (num14 < array3.Length)
								{
									val9 = array3[num14];
								}
								if (val9 == null)
								{
									continue;
								}
								if ("".Equals(language2))
								{
									val9.Default = array4[num8];
									continue;
								}
								ArrayList languageTexts2 = val9.LanguageTexts;
								if (dictionary4.TryGetValue(language2, out value))
								{
									languageTexts2[value] = array4[num8];
								}
							}
							else if (!string.IsNullOrEmpty(array4[num8]))
							{
								flag3 = true;
								APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportUnusedToken_Error, array4[num8]), (Severity)2, num2, num8));
							}
						}
					}
					num++;
				}
				num2++;
			}
			while (!flag4 && text != null);
			alarms = list.ToArray();
		}
		catch (Exception ex)
		{
			APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(ex.Message, (Severity)1, UNDEFINED, UNDEFINED));
			flag = false;
		}
		APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportFinalMessage(flag2, flag3));
		if (flag && (flag2 || flag3) && 3 == (int)APEnvironment.MessageService.Prompt(Strings.ImportAlarmsPrompt_Text, (PromptChoice)2, (PromptResult)3, "ImportAlarmsPrompt_Text", new object[0]))
		{
			flag = false;
		}
		return flag;
	}

	private string GetFilenameToImport(string stLastFilePath)
	{
		string result = null;
		using (OpenFileDialog openFileDialog = new OpenFileDialog())
		{
			openFileDialog.Filter = Strings.AlarmExImportFileFilterCsv_Text;
			openFileDialog.Title = Strings.AlarmImportTitle_Text;
			openFileDialog.DefaultExt = "csv";
			openFileDialog.CheckFileExists = true;
			if (stLastFilePath == null)
			{
				openFileDialog.InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
			}
			else if (Path.GetExtension(stLastFilePath) == ".csv")
			{
				openFileDialog.FileName = stLastFilePath;
			}
			else
			{
				openFileDialog.InitialDirectory = Path.GetDirectoryName(stLastFilePath);
			}
			if (DialogResult.OK == openFileDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm))
			{
				result = openFileDialog.FileName;
			}
		}
		return result;
	}
}
