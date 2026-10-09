using System;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class LDictionaryCI<TValue> : LDictionary<string, TValue>
{
	public LDictionaryCI()
		: base((IEqualityComparer<string>)StringComparer.OrdinalIgnoreCase)
	{
	}
}
