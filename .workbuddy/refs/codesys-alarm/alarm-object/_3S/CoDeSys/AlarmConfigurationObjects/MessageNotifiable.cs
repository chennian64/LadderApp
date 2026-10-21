using System.Collections.Generic;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{848EF233-9252-4489-B50F-08932A4C2912}")]
[StorageVersion("3.4.3.0")]
internal sealed class MessageNotifiable : AbstractNotifiable, IMessageNotifiable, IAlarmNotifiable, IConfigurable
{
	[DefaultSerialization("Message")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stMessage;

	public string Name => Strings.MessageNotifiable_Name;

	public string Details
	{
		get
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			if (string.IsNullOrEmpty(_stMessage))
			{
				throw new IncompleteConfigurationException((object)this);
			}
			return _stMessage;
		}
	}

	public string Message
	{
		get
		{
			return _stMessage;
		}
		set
		{
			_stMessage = value;
		}
	}

	public IAlarmNotifiable NewInstance => (IAlarmNotifiable)(object)new MessageNotifiable();

	public SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition, int iIndex)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stMessage))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stMessage, (EditorPosition)5, tablePosition);
		}
		return list.ToArray();
	}

	public string GetContentString(EditorPosition position)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Invalid comparison between I8 and Unknown
		string result = string.Empty;
		if (5 == (long)position)
		{
			result = _stMessage;
		}
		return result;
	}

	public IMessage Replace(EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between I8 and Unknown
		if (5 == (long)position)
		{
			AlarmCommon.Replace(ref _stMessage, nPositionOffset, nLength, stReplacement);
		}
		return null;
	}
}
