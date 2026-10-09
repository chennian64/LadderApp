using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{7AC6A440-4662-4BD2-8749-40D1C2109F7C}")]
public class SFCPropertiesComparer : IObjectPropertyComparer
{
	public bool AcceptsObjectProperty(Guid propertyTypeGuid)
	{
		return propertyTypeGuid == SFCProperty.Guid;
	}

	public bool CheckEquality(IObjectProperty leftProperty, IObjectProperty rightProperty, bool ignoreWhitespace, bool ignoreComments, bool ignoreProperties)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Expected O, but got Unknown
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Expected O, but got Unknown
		ISFCProperty2 val = (ISFCProperty2)leftProperty;
		ISFCProperty2 val2 = (ISFCProperty2)rightProperty;
		if (val == null && val2 == null)
		{
			return true;
		}
		if ((val == null && val2 != null) || (val != null && val2 == null))
		{
			return false;
		}
		if (((ISFCProperty)val).CalcActiveTransOnly != ((ISFCProperty)val2).CalcActiveTransOnly)
		{
			return false;
		}
		if (val.UseDefaults != val2.UseDefaults)
		{
			return false;
		}
		if (!string.Equals(((ISFCProperty)val).LibCompany, ((ISFCProperty)val2).LibCompany, StringComparison.OrdinalIgnoreCase))
		{
			return false;
		}
		if (!string.Equals(((ISFCProperty)val).LibNamespace, ((ISFCProperty)val2).LibNamespace, StringComparison.OrdinalIgnoreCase))
		{
			return false;
		}
		if (!string.Equals(((ISFCProperty)val).LibTitle, ((ISFCProperty)val2).LibTitle, StringComparison.OrdinalIgnoreCase))
		{
			return false;
		}
		if (!string.Equals(((ISFCProperty)val).LibVersion, ((ISFCProperty)val2).LibVersion, StringComparison.OrdinalIgnoreCase))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)0, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)1, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)2, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)3, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)4, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)5, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)6, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)7, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)8, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)9, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)10, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)11, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)13, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		if (!FlagsEquals((ISFCProperty)(object)val, (ISFCProperty)(object)val2, (Flags)14, ignoreWhitespace, ignoreComments, ignoreProperties))
		{
			return false;
		}
		return true;
	}

	private bool FlagsEquals(ISFCProperty sfcPropertyLeft, ISFCProperty sfcPropertyRight, Flags flag, bool ignoreWhitespace, bool ignoreComments, bool ignoreProperties)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		ISFCPropertyFlagData flagData = sfcPropertyLeft.GetFlagData(flag);
		ISFCPropertyFlagData flagData2 = sfcPropertyRight.GetFlagData(flag);
		if (flagData.Declare != flagData2.Declare)
		{
			return false;
		}
		if (flagData.Use != flagData2.Use)
		{
			return false;
		}
		return true;
	}
}
