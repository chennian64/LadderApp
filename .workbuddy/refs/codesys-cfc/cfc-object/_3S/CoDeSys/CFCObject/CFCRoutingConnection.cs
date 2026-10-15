using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{93C117EB-0884-403B-B01E-28B89F47E041}")]
[StorageVersion("3.5.3.0")]
public class CFCRoutingConnection : GenericObject2, ICFCRoutingConnection2, ICFCRoutingConnection
{
	[DefaultSerialization("ConnectionId")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private long _nConnectionId;

	[DefaultSerialization("StartPoint")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCPoint _startpoint;

	[DefaultSerialization("Unroutable")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bUnroutable;

	[DefaultSerialization("CorrespondingPageId")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private long? _nCorrespondingPageId;

	[DefaultSerialization("Locked")]
	[StorageVersion("3.5.5.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bLocked;

	public long ConnectionId
	{
		get
		{
			return _nConnectionId;
		}
		set
		{
			_nConnectionId = value;
		}
	}

	public ICFCPoint StartPoint
	{
		get
		{
			return _startpoint;
		}
		set
		{
			_startpoint = value;
		}
	}

	public bool IsUnroutable
	{
		get
		{
			return _bUnroutable;
		}
		set
		{
			_bUnroutable = value;
		}
	}

	public long? CorrespondingPageId
	{
		get
		{
			return _nCorrespondingPageId;
		}
		set
		{
			_nCorrespondingPageId = value;
		}
	}

	public bool IsLocked
	{
		get
		{
			return _bLocked;
		}
		set
		{
			_bLocked = value;
		}
	}

	public override bool Equals(object obj)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		if (obj == null || !(obj is ICFCRoutingConnection))
		{
			return false;
		}
		return ((ICFCRoutingConnection)obj).ConnectionId == _nConnectionId;
	}

	public override int GetHashCode()
	{
		return _nConnectionId.GetHashCode();
	}
}
