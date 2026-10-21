using System;
using System.Text;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Messages;

internal sealed class AlarmManagementMessage : IMessage
{
	private int _iProjectHandle;

	private Guid _objectGuid = Guid.Empty;

	private long _lPosition;

	private short _sPositionOffset;

	private short _sLength;

	private string _stText;

	private Severity _severity;

	public int ProjectHandle
	{
		get
		{
			return _iProjectHandle;
		}
		set
		{
			_iProjectHandle = value;
		}
	}

	public Guid ObjectGuid
	{
		get
		{
			return _objectGuid;
		}
		set
		{
			_objectGuid = value;
		}
	}

	public long Position
	{
		get
		{
			return _lPosition;
		}
		set
		{
			_lPosition = value;
		}
	}

	public short PositionOffset
	{
		get
		{
			return _sPositionOffset;
		}
		set
		{
			_sPositionOffset = value;
		}
	}

	public short Length
	{
		get
		{
			return _sLength;
		}
		set
		{
			_sLength = value;
		}
	}

	public string Text
	{
		get
		{
			return _stText;
		}
		set
		{
			_stText = value;
		}
	}

	public Severity Severity
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _severity;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_severity = value;
		}
	}

	internal static AlarmManagementMessage CreateInstance(IMessage template)
	{
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		return new AlarmManagementMessage
		{
			_iProjectHandle = template.ProjectHandle,
			_lPosition = template.Position,
			_objectGuid = template.ObjectGuid,
			_severity = template.Severity,
			_sLength = template.Length,
			_sPositionOffset = template.PositionOffset,
			_stText = template.Text
		};
	}

	public override bool Equals(object obj)
	{
		if (obj is AlarmManagementMessage)
		{
			AlarmManagementMessage alarmManagementMessage = (AlarmManagementMessage)obj;
			return GetHashCode() == alarmManagementMessage.GetHashCode();
		}
		return false;
	}

	public override int GetHashCode()
	{
		return ToString().GetHashCode();
	}

	public override string ToString()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		StringBuilder stringBuilder = new StringBuilder(128);
		stringBuilder.Append(_severity);
		stringBuilder.Append("\\t");
		stringBuilder.Append(_stText);
		stringBuilder.Append("\\t");
		stringBuilder.Append(_iProjectHandle);
		stringBuilder.Append("\\t");
		stringBuilder.Append(_objectGuid);
		stringBuilder.Append("\\t");
		stringBuilder.Append(_lPosition);
		return stringBuilder.ToString();
	}
}
