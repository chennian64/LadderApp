using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{C994F6E0-311A-4a1c-BC38-75FE34892406}")]
[StorageVersion("3.3.0.0")]
public class CFCInputPin : AbstractCFCPin, ICFCExtensiblePin, ICFCPin, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("IsExtensiblePin")]
	[StorageVersion("3.5.8.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bExtensiblePin;

	public override PinDirection Direction => (PinDirection)0;

	public override bool HasSetReset => false;

	public bool IsExtensiblePin
	{
		get
		{
			return _bExtensiblePin;
		}
		set
		{
			_bExtensiblePin = value;
		}
	}
}
