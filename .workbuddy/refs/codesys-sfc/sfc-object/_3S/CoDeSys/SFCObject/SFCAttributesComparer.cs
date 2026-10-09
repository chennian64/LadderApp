using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{1EE7C440-9107-4E09-917A-E51A7FDE07F1}")]
public class SFCAttributesComparer : IDiffComparer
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

	public bool Equals(object leftItem, object rightItem, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Expected O, but got Unknown
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Expected O, but got Unknown
		ISFCAttribute val = (ISFCAttribute)leftItem;
		ISFCAttribute val2 = (ISFCAttribute)rightItem;
		if (val == null || val2 == null)
		{
			throw new Exception("not SFCAttributes");
		}
		if (val.AttributeId != val2.AttributeId)
		{
			return false;
		}
		bool result = TextsEqual(val.Value.Value, val2.Value.Value, bIgnoreWhitespace);
		if (val.AttributeId == Common.GUID_ATTRIBUTE_COMMENT)
		{
			if (!bIgnoreComments)
			{
				return result;
			}
			return true;
		}
		return result;
	}

	public int GetHashCode(object item, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		return 0;
	}
}
