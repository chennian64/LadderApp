using System;
using System.Collections.Generic;

namespace _3S.CoDeSys.NWLEditor;

internal class PinComparer : IEqualityComparer<AbstractPin>
{
	public bool Equals(AbstractPin x, AbstractPin y)
	{
		if (x.Name.Equals(y.Name, StringComparison.OrdinalIgnoreCase))
		{
			return x.Input == y.Input;
		}
		return false;
	}

	public int GetHashCode(AbstractPin obj)
	{
		return obj.Name.GetHashCode() ^ obj.Input.GetHashCode();
	}
}
