using System;
using System.Text;
using _3S.CoDeSys.Core.Device;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.TargetSettings;
using _3S.CoDeSys.DeviceObject;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal static class AlarmCommon
{
	internal static bool AcceptsParentObject(IObject parentObject)
	{
		return parentObject is IAlarmConfigurationObject;
	}

	internal static void Replace(ref string stString, short nPositionOffset, int nLength, string stReplacement)
	{
		stString = stString.Remove(nPositionOffset, nLength);
		stString = stString.Insert(nPositionOffset, stReplacement);
	}

	internal static string Replace(string stExpression, IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between I4 and Unknown
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Invalid comparison between I4 and Unknown
		string text = string.Empty;
		string text2 = string.Empty;
		if (2 == (int)node.MatchType)
		{
			ICrossReferenceNode2 val = (ICrossReferenceNode2)(object)((node is ICrossReferenceNode2) ? node : null);
			if (val != null)
			{
				text = val.ShadowedOldText;
				text2 = val.ShadowedNewText;
			}
		}
		else if (1 == (int)node.MatchType)
		{
			text = renameOperation.OldName;
			text2 = renameOperation.NewName;
		}
		int length = text.Length;
		string text3 = string.Empty;
		if (stExpression.Length >= ((IMessage)node).PositionOffset + length)
		{
			text3 = stExpression.Substring(((IMessage)node).PositionOffset, length);
		}
		if (text3.Equals(text, StringComparison.OrdinalIgnoreCase))
		{
			return stExpression.Substring(0, ((IMessage)node).PositionOffset) + text2 + stExpression.Substring(((IMessage)node).PositionOffset + length);
		}
		return stExpression;
	}

	internal static bool IsTargetSettingKeySet(IObject obj, IRegisteredTargetSetting targetSetting)
	{
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Expected O, but got Unknown
		bool result = (bool)targetSetting.DefaultValue;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(obj.MetaObject.ProjectHandle, obj.MetaObject.ObjectGuid, typeof(IDeviceObject));
		if (val != null)
		{
			IDeviceObject val2 = (IDeviceObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(val.ProjectHandle, val.ObjectGuid).Object;
			IDeviceObject5 val3 = (IDeviceObject5)(object)((val2 is IDeviceObject5) ? val2 : null);
			IDeviceIdentification val4 = null;
			val4 = ((val3 != null) ? val3.DeviceIdentificationNoSimulation : val2.DeviceIdentification);
			result = targetSetting.GetBoolValue(APEnvironment.TargetSettingsMgr.Settings.GetTargetSettingsById(val4));
		}
		return result;
	}

	internal static int AppendToStringBuilder(StringBuilder sb, string stTextToAppend, int iAppendCounter, params string[] stTexts)
	{
		if (stTextToAppend != null)
		{
			sb.Append(stTextToAppend);
		}
		if (stTexts != null)
		{
			foreach (string value in stTexts)
			{
				sb.Append(value);
			}
		}
		return iAppendCounter + 1;
	}
}
