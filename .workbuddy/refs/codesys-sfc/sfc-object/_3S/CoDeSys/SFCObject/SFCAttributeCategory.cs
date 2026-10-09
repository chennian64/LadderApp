using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{679ADACF-F2A4-4167-A3F7-D21CFC5D451F}")]
[StorageVersion("3.3.0.0")]
public class SFCAttributeCategory : AbstractAttribute, ISFCAttributeCategory, IGenericObject, IArchivable, ICloneable, IComparable
{
	public override string StringIdPrefix => SFCAttributeFactory.TOKEN_CATEGORY;
}
