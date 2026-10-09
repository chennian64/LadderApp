using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{A94BB75D-5FB3-40ad-9D01-41D5B980784D}")]
[StorageVersion("3.3.0.0")]
public class SFCActionAssociation : SFCElement, ISFCActionAssociation, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	public ISFCAttribute Qualifier => GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_QUALIFIER);

	public override string VariableName => $"_{Common.EncodeIdentifier(base.Name)}";

	public override IInputAssistantCategory[] InputAssistantCategories => SFCItem.INPUT_ASSISTANT_CATEGORIES_ACTIONS;

	public override string GetVariableType(string stNamespace)
	{
		if (stNamespace != null && stNamespace.Length > 0)
		{
			return stNamespace + "." + GetVariableType(null);
		}
		return "SFCActionType";
	}

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitActionAssociation((ISFCActionAssociation)(object)this);
	}

	public override IInputAssistantCategory[] GetInputAssistantCategories(Guid guidAttribute)
	{
		if (guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_QUALIFIER)
		{
			return SFCItem.INPUT_ASSISTANT_CATEGORIES_QUALIFIERS;
		}
		return base.GetInputAssistantCategories(guidAttribute);
	}
}
