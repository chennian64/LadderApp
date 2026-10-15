using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{B3E42B54-B8F2-45D3-825D-747F82F244A0}")]
[StorageVersion("3.5.3.0")]
public class CFCPoint : GenericObject2, ICFCPoint
{
	[DefaultSerialization("X")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _nX;

	[DefaultSerialization("Y")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _nY;

	[DefaultSerialization("IsJoint")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bIsJoint;

	[DefaultSerialization("Flags")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _flags;

	public int X
	{
		get
		{
			return _nX;
		}
		set
		{
			_nX = value;
		}
	}

	public int Y
	{
		get
		{
			return _nY;
		}
		set
		{
			_nY = value;
		}
	}

	public bool IsJoint
	{
		get
		{
			//IL_0015: Unknown result type (might be due to invalid IL or missing references)
			return ((Enum)(PointFlags)Enum.ToObject(typeof(PointFlags), _flags)).HasFlag((Enum)(object)(PointFlags)16);
		}
		set
		{
			//IL_003d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0044: Unknown result type (might be due to invalid IL or missing references)
			//IL_004a: Expected I4, but got Unknown
			//IL_0019: Unknown result type (might be due to invalid IL or missing references)
			//IL_0020: Unknown result type (might be due to invalid IL or missing references)
			//IL_0026: Expected I4, but got Unknown
			if (value)
			{
				_flags = (PointFlags)Enum.ToObject(typeof(PointFlags), _flags) | 0x10;
			}
			else
			{
				_flags = (PointFlags)Enum.ToObject(typeof(PointFlags), _flags) & -17;
			}
		}
	}

	public bool IsControlpoint => ((Enum)Flags).HasFlag((Enum)(object)(PointFlags)256);

	public PointFlags Flags
	{
		get
		{
			//IL_0015: Unknown result type (might be due to invalid IL or missing references)
			return (PointFlags)Enum.ToObject(typeof(PointFlags), _flags);
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0007: Expected I4, but got Unknown
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			//IL_002b: Unknown result type (might be due to invalid IL or missing references)
			_flags = (int)value;
			if (((Enum)value).HasFlag((Enum)(object)(PointFlags)16) && !_bIsJoint)
			{
				_bIsJoint = true;
			}
			else if (!((Enum)value).HasFlag((Enum)(object)(PointFlags)16) && _bIsJoint)
			{
				_bIsJoint = false;
			}
		}
	}

	public CFCPoint()
	{
	}

	public CFCPoint(int nX, int nY)
	{
		_nX = nX;
		_nY = nY;
		_bIsJoint = false;
	}

	public CFCPoint(int nX, int nY, bool bIsJoint)
	{
		_nX = nX;
		_nY = nY;
		_bIsJoint = bIsJoint;
	}

	public CFCPoint(int nX, int nY, bool bIsJoint, PointFlags flags)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Expected I4, but got Unknown
		_nX = nX;
		_nY = nY;
		_bIsJoint = bIsJoint;
		_flags = (int)flags;
	}

	public Point ToPoint()
	{
		return new Point(_nX, _nY);
	}

	public override bool Equals(object obj)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		if (obj == null || !(obj is ICFCPoint))
		{
			return false;
		}
		if (((ICFCPoint)obj).X == X)
		{
			return ((ICFCPoint)obj).Y == Y;
		}
		return false;
	}

	public override int GetHashCode()
	{
		return (X + Y).GetHashCode();
	}
}
