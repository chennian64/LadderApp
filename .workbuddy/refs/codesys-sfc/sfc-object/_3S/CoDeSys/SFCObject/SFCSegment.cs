using System;
using System.Diagnostics;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{F1DB7F6F-4774-46a6-AD9B-A94414F875FC}")]
[StorageVersion("3.3.0.0")]
public class SFCSegment : SFCContainer, ISFCSegment, ISFCContainer, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	public int ElementCount => base.Count;

	public ISFCSegmentElement GetElement(int idx)
	{
		ISFCElement obj = Get(idx);
		return (ISFCSegmentElement)(object)((obj is ISFCSegmentElement) ? obj : null);
	}

	public void InsertElement(int idx, ISFCSegmentElement elem)
	{
		Insert(idx, (ISFCElement)(object)elem);
	}

	public void AppendElement(ISFCSegmentElement elem)
	{
		Append((ISFCElement)(object)elem);
	}

	public void RemoveElement(int idx)
	{
		Remove(idx);
	}

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitSegment((ISFCSegment)(object)this);
	}

	private void CheckConsistency()
	{
		for (int i = 0; i < ElementCount; i++)
		{
			ISFCSegmentElement element = GetElement(i);
			if (((ISFCItem)element).IdParent != Id)
			{
				if (Debugger.IsAttached)
				{
					Debugger.Break();
					string text = $"Inconsistency detected!\r\n\r\nThe SFC segment element with Id {((ISFCItem)element).Id} has wrong IdParent value of {((ISFCItem)element).IdParent}.\r\nExpect value is {Id}";
					APEnvironment.MessageService.Error(text, "InconsistencyWrongIdParent", new object[0]);
				}
				if (element is SFCItem)
				{
					(element as SFCItem).IdParent = Id;
				}
			}
		}
	}

	public override void AfterDeserialize()
	{
		base.AfterDeserialize();
		CheckConsistency();
	}

	public override void AfterClone()
	{
		base.AfterClone();
		CheckConsistency();
	}
}
