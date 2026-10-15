using System;
using System.Collections.Generic;

namespace _3S.CoDeSys.CFCEditor;

internal class CaseInsensitiveEqualityComparer : IEqualityComparer<string>
{
	internal static readonly CaseInsensitiveEqualityComparer Singleton = new CaseInsensitiveEqualityComparer();

	public bool Equals(string x, string y)
	{
		return string.Equals(x, y, StringComparison.OrdinalIgnoreCase);
	}

	public int GetHashCode(string obj)
	{
		return obj.ToLowerInvariant().GetHashCode();
	}
}
