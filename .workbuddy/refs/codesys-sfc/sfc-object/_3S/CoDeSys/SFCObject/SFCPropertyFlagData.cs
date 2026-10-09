using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{24565A38-6368-4874-AB9A-0EF7EC269521}")]
[StorageVersion("3.3.0.0")]
public class SFCPropertyFlagData : GenericObject2, ISFCPropertyFlagData
{
	[DefaultSerialization("Use")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bUse;

	[DefaultSerialization("Declare")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bDeclare;

	public bool Use
	{
		get
		{
			return _bUse;
		}
		set
		{
			_bUse = value;
		}
	}

	public bool Declare
	{
		get
		{
			return _bDeclare;
		}
		set
		{
			_bDeclare = value;
		}
	}

	public void AssignFrom(ISFCPropertyFlagData source)
	{
		Use = source.Use;
		Declare = source.Declare;
	}
}
