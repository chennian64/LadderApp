using System;
using System.Drawing;
using System.Text.RegularExpressions;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal static class Utils
{
	internal const int MAX_COLUMNS_PER_ROW = 20;

	private static IAlarmColumnLookup2 s_AlarmColumnLookup;

	internal static IAlarmColumnLookup2 AlarmColumnLookup => GetAlarmColumnLookup(null);

	internal static Guid GetTypeGuid(Type type)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		return ((TypeGuidAttribute)type.GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;
	}

	internal static string GetAlarmStateTransitionName(AlarmStateTransition alarmStateTransition)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Expected I4, but got Unknown
		string text = null;
		return (alarmStateTransition - 1) switch
		{
			0 => Strings.AlarmStateTransitionActivate_Name, 
			1 => Strings.AlarmStateTransitionDeactivate_Name, 
			2 => Strings.AlarmStateTransitionACK_Name, 
			3 => Strings.AlarmStateTransitionConfirm_Name, 
			_ => "???", 
		};
	}

	internal static string GetAlarmStateName(AlarmState alarmState)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Expected I4, but got Unknown
		string text = null;
		return (int)alarmState switch
		{
			0 => Strings.AlarmStateNormal_Name, 
			2 => Strings.AlarmStateActive_Name, 
			4 => Strings.AlarmStateActiveAcknowledged_Name, 
			3 => Strings.AlarmStateWaitingForConfirmation_Name, 
			_ => "???", 
		};
	}

	internal static float FontSizePx2Pt(float fPxSize)
	{
		return fPxSize * 3f / 4f;
	}

	internal static float FontSizePt2Px(float fPtSize)
	{
		return fPtSize * 4f / 3f;
	}

	internal static Icon GetIcon(string stIconName)
	{
		return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Utils), $"_3S.CoDeSys.AlarmConfigurationEditors.Resources.{stIconName}.ico");
	}

	internal static bool IsValidAlarmID(string stID)
	{
		bool flag = true;
		if (flag)
		{
			flag = !stID.Contains("__") && !stID.StartsWith("_");
		}
		if (flag)
		{
			flag = new Regex("^[a-zA-Z0-9_]*$").IsMatch(stID);
		}
		return flag;
	}

	internal static IAlarmColumnLookup2 GetAlarmColumnLookup(IAlarm alarm)
	{
		if (s_AlarmColumnLookup == null)
		{
			s_AlarmColumnLookup = (IAlarmColumnLookup2)(object)new AlarmTableColumns();
		}
		if (alarm != null)
		{
			int num = 1;
			int num2 = 2;
			IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			if (val != null)
			{
				num2 = val.CountLatchVariables;
				num = val.CountMessages;
			}
			s_AlarmColumnLookup.Initialize(num, num2);
		}
		return s_AlarmColumnLookup;
	}

	internal static AlarmGroupObjectEditorController GetAlarmGroupObjectEditorController()
	{
		AlarmGroupObjectEditorController result = null;
		if (APEnvironment.Engine.Frame != null && APEnvironment.Engine.Frame.EditorViewInFront != null && APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView)
		{
			result = ((AlarmGroupObjectEditorView)(object)APEnvironment.Engine.Frame.EditorViewInFront).GetController();
		}
		return result;
	}

	internal static string GetAdditionalTextID(IAlarm alarm, int iWhichMessage)
	{
		return GetAdditionalTextID(alarm.ID, iWhichMessage);
	}

	internal static string GetAdditionalTextID(string stAlarmID, int iWhichMessage)
	{
		return $"##{stAlarmID}##_{iWhichMessage}";
	}

	internal static bool FindOperator(string stSTSnippet, out int iPosStart, out int iPosEnd, params string[] stOperators)
	{
		iPosStart = -1;
		iPosEnd = -1;
		bool flag = false;
		if (stOperators != null)
		{
			int num = 0;
			while (!flag && num < stOperators.Length)
			{
				int num2 = stSTSnippet.IndexOf(stOperators[num]);
				if (0 <= num2)
				{
					flag = true;
					iPosStart = num2;
					iPosEnd = num2 + stOperators[num].Length;
				}
				else
				{
					num++;
				}
			}
		}
		return flag;
	}

	internal static DateTime ConvertToDateTime(long lTimestamp)
	{
		return new DateTime(lTimestamp).AddYears(1600);
	}

	internal static long ConvertFromDateTime(DateTime dtTimestamp)
	{
		return dtTimestamp.AddYears(-1600).Ticks;
	}

	internal static ByteOrder GetByteOrder(Guid gdApplication)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		ByteOrder result = (ByteOrder)0;
		ICompileContext referenceContextIfAvailable = ((ILanguageModelManager2)APEnvironment.LanguageModelMgr).GetReferenceContextIfAvailable(gdApplication);
		if (referenceContextIfAvailable != null && referenceContextIfAvailable.Codegenerator != null && referenceContextIfAvailable.Codegenerator.MotorolaByteOrder)
		{
			result = (ByteOrder)1;
		}
		return result;
	}
}
