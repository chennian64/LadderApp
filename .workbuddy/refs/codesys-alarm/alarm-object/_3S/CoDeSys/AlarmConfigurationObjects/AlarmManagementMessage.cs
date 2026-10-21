using System;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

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

	internal AlarmManagementMessage(string stText, int iProjectHandle, Guid gdObject, long lPosition, Severity severity)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		_stText = stText;
		_iProjectHandle = iProjectHandle;
		_objectGuid = gdObject;
		_lPosition = lPosition;
		_severity = severity;
	}
}
