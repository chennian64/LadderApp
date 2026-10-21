using System;
using System.Collections.Generic;
using _3S.CoDeSys.LibManObject;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal static class LibraryUtility
{
	private const string AlarmManagerLibraryPlaceholder = "AlarmManager";

	private const string AlarmManagerLibraryDefaultResolution = "AlarmManager, 3.4.2.0 (System)";

	public static bool TryToInsertAlarmManagerLibrary(int nProjectHandle, Guid gdApplication)
	{
		bool result = false;
		try
		{
			LoadLibrary(nProjectHandle, gdApplication, "AlarmManager", "AlarmManager, 3.4.2.0 (System)");
			result = true;
		}
		catch
		{
		}
		return result;
	}

	private static void LoadLibrary(int nProjectHandle, Guid gdApplication, string stPlaceholderToLoad, string stDefaultResolutionDisplayNameToLoad)
	{
		List<string> list = new List<string>();
		list.AddRange(((ILibraryLoader3)APEnvironment.LibraryLoader).GetReferencedLibraries(nProjectHandle, Guid.Empty, (string)null, (string)null));
		if (Guid.Empty != gdApplication)
		{
			list.AddRange(((ILibraryLoader3)APEnvironment.LibraryLoader).GetReferencedLibraries(nProjectHandle, gdApplication, (string)null, (string)null));
		}
		string text = FindCorrelatingLibIf(stDefaultResolutionDisplayNameToLoad, list);
		if (text == null)
		{
			if (stPlaceholderToLoad == null)
			{
				((ILibraryLoader)APEnvironment.LibraryLoader).LoadSystemLibrary(stDefaultResolutionDisplayNameToLoad, nProjectHandle, gdApplication);
			}
			else
			{
				APEnvironment.LibraryLoader.LoadPlaceholderLibrary(stPlaceholderToLoad, stDefaultResolutionDisplayNameToLoad, nProjectHandle, gdApplication, Guid.Empty, true);
			}
		}
	}

	private static string FindCorrelatingLibIf(string stLibtoLoad, IEnumerable<string> stsCurrentLibs)
	{
		string text = null;
		string text2 = null;
		string text3 = null;
		string result = null;
		if (((ILibraryLoader3)APEnvironment.LibraryLoader).ParseDisplayName(stLibtoLoad, ref text, ref text2, ref text3))
		{
			foreach (string stsCurrentLib in stsCurrentLibs)
			{
				string text4 = null;
				string text5 = null;
				string text6 = null;
				if (((ILibraryLoader3)APEnvironment.LibraryLoader).ParseDisplayName(stsCurrentLib, ref text4, ref text5, ref text6) && text6 == text3 && text4 == text)
				{
					result = stsCurrentLib;
					break;
				}
			}
		}
		return result;
	}
}
