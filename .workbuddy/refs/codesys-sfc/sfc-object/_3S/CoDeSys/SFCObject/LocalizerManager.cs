using System;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class LocalizerManager
{
	private static LocalizerManager s_singleton;

	private LDictionary<Guid, ISFCLocalizer> _factories = new LDictionary<Guid, ISFCLocalizer>();

	public static LocalizerManager Singleton
	{
		get
		{
			if (s_singleton == null)
			{
				s_singleton = new LocalizerManager();
			}
			return s_singleton;
		}
	}

	private LocalizerManager()
	{
	}

	public ISFCLocalizer GetLocalizer(Guid guidLocalizer)
	{
		if (!_factories.TryGetValue(guidLocalizer, out var value))
		{
			value = APEnvironment.TryCreateLocalizer(guidLocalizer);
			_factories[guidLocalizer] = value;
		}
		return value;
	}
}
