using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{7E39AC27-154F-419a-A255-6A6CF37D5ED0}")]
[StorageVersion("3.3.0.0")]
public class SFCJump : SFCElement, ISFCJump, ISFCSegmentElement, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	public override IInputAssistantCategory[] InputAssistantCategories => SFCItem.INPUT_ASSISTANT_CATEGORIES_JUMPS;

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitJump((ISFCJump)(object)this);
	}
}
