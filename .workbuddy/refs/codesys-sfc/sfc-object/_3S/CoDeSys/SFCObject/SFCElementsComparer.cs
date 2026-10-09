using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{33BFB6D1-5B33-4642-B31E-25B893A116B5}")]
public class SFCElementsComparer : IDiffComparer
{
	private bool TextsEqual(string stLeft, string stRight, bool bIgnoreWhitespace)
	{
		if ((string.IsNullOrEmpty(stLeft) && !string.IsNullOrEmpty(stRight)) || (!string.IsNullOrEmpty(stLeft) && string.IsNullOrEmpty(stRight)))
		{
			return false;
		}
		if (stLeft == null && stRight == null)
		{
			return true;
		}
		if ((stLeft == null && stRight != null) || (stLeft != null && stRight == null))
		{
			return false;
		}
		if (stLeft.Trim() != stRight.Trim())
		{
			return false;
		}
		if (stLeft != stRight && !bIgnoreWhitespace)
		{
			return false;
		}
		return true;
	}

	private bool AttributesEqual(ISFCElement sfcElementLeft, ISFCElement sfcElementRight, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		if (((ISFCAttributeContainer)sfcElementLeft).Attributes.Length != ((ISFCAttributeContainer)sfcElementRight).Attributes.Length)
		{
			return false;
		}
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)sfcElementLeft).Attributes;
		foreach (ISFCAttribute val in attributes)
		{
			ISFCAttribute attribute = ((ISFCAttributeContainer)sfcElementRight).GetAttribute(val.AttributeId);
			if (attribute == null)
			{
				return false;
			}
			if (val.AttributeId == Common.GUID_ATTRIBUTE_COMMENT)
			{
				if (!TextsEqual(val.Value.Value, attribute.Value.Value, bIgnoreWhitespace) && !bIgnoreComments)
				{
					return false;
				}
			}
			else if (val.Value.Value != attribute.Value.Value)
			{
				return false;
			}
		}
		return true;
	}

	public bool Equals(object leftElement, object rightElement, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Expected O, but got Unknown
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected O, but got Unknown
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Expected O, but got Unknown
		ISFCElement val = (ISFCElement)leftElement;
		_ = (ISFCElement)rightElement;
		if ((int)val == 0 || rightElement == null)
		{
			throw new Exception("not SFCElements");
		}
		if (((object)val).GetType() != rightElement.GetType())
		{
			return false;
		}
		if (leftElement is ISFCStep)
		{
			ISFCStep val2 = (ISFCStep)leftElement;
			ISFCStep val3 = (ISFCStep)rightElement;
			if (!TextsEqual(((ISFCElement)val2).VariableName, ((ISFCElement)val3).VariableName, bIgnoreWhitespace: false))
			{
				return false;
			}
			if (val2.ActionCount != val3.ActionCount)
			{
				return false;
			}
			if (!AttributesEqual(((ISFCItem)val2).Element, ((ISFCItem)val3).Element, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
			{
				return false;
			}
			for (int i = 0; i < val2.ActionCount; i++)
			{
				if (!Equals(val2.GetActionAssociation(i), val3.GetActionAssociation(i), bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
				{
					return false;
				}
			}
		}
		else if (leftElement is ISFCTransition)
		{
			ISFCTransition val4 = (ISFCTransition)((leftElement is ISFCTransition) ? leftElement : null);
			ISFCTransition val5 = (ISFCTransition)((rightElement is ISFCTransition) ? rightElement : null);
			if (!AttributesEqual(((ISFCItem)val4).Element, ((ISFCItem)val5).Element, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
			{
				return false;
			}
		}
		else if (leftElement is ISFCJump)
		{
			ISFCJump val6 = (ISFCJump)((leftElement is ISFCJump) ? leftElement : null);
			ISFCJump val7 = (ISFCJump)((rightElement is ISFCJump) ? rightElement : null);
			if (!AttributesEqual(((ISFCItem)val6).Element, ((ISFCItem)val7).Element, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
			{
				return false;
			}
		}
		else
		{
			if (leftElement is ISFCMacro)
			{
				ISFCMacro val8 = (ISFCMacro)((leftElement is ISFCMacro) ? leftElement : null);
				ISFCMacro val9 = (ISFCMacro)((rightElement is ISFCMacro) ? rightElement : null);
				if (!AttributesEqual(((ISFCItem)val8).Element, ((ISFCItem)val9).Element, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
				{
					return false;
				}
				return Equals(val8.GetSegment(), val9.GetSegment(), bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties);
			}
			if (leftElement is ISFCBranch)
			{
				ISFCBranch val10 = (ISFCBranch)((leftElement is ISFCBranch) ? leftElement : null);
				ISFCBranch val11 = (ISFCBranch)((rightElement is ISFCBranch) ? rightElement : null);
				if (val10.SegmentCount != val11.SegmentCount)
				{
					return false;
				}
				if (val10.Parallel != val11.Parallel)
				{
					return false;
				}
				if (!AttributesEqual(((ISFCItem)val10).Element, ((ISFCItem)val11).Element, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
				{
					return false;
				}
				for (int j = 0; j < val10.SegmentCount; j++)
				{
					if (!Equals(val10.GetSegment(j), val11.GetSegment(j), bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
					{
						return false;
					}
				}
			}
			else if (leftElement is ISFCActionAssociation)
			{
				ISFCActionAssociation val12 = (ISFCActionAssociation)((leftElement is ISFCActionAssociation) ? leftElement : null);
				ISFCActionAssociation val13 = (ISFCActionAssociation)((rightElement is ISFCActionAssociation) ? rightElement : null);
				if (!AttributesEqual(((ISFCItem)val12).Element, ((ISFCItem)val13).Element, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
				{
					return false;
				}
			}
			else
			{
				if (!(leftElement is ISFCSegment))
				{
					throw new Exception("Unknown SFCElement");
				}
				ISFCSegment val14 = (ISFCSegment)((leftElement is ISFCSegment) ? leftElement : null);
				ISFCSegment val15 = (ISFCSegment)((rightElement is ISFCSegment) ? rightElement : null);
				if (val14.ElementCount != val15.ElementCount)
				{
					return false;
				}
				for (int k = 0; k < val14.ElementCount; k++)
				{
					if (!Equals(val14.GetElement(k), val15.GetElement(k), bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
					{
						return false;
					}
				}
			}
		}
		return true;
	}

	public int GetHashCode(object item, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		return 0;
	}
}
