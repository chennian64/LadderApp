using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{1570565E-4CD5-490e-9211-F9985790D5DB}")]
[StorageVersion("3.3.0.0")]
public class CFCInOutPin : AbstractCFCPin
{
	public override PinDirection Direction => (PinDirection)2;

	public override bool HasSetReset => false;
}
