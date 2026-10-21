using System;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class Guids
{
	internal static readonly Guid ALARM_CLASS_NAMESPACE = new Guid("{94A1CDAE-2696-4443-BFBA-F6ACACDE92C5}");

	internal static readonly Guid ALARM_CLASS_TEMPLATE_NAMESPACE = new Guid("{5BB76618-5DA7-468C-8432-218C3C2DA1DB}");

	internal static readonly Guid ALARM_GROUP_NAMESPACE = new Guid("{D7F75B36-A2B7-4730-9997-1B64BF5646C4}");

	internal static readonly Guid ALARM_STORAGE_NAMESPACE = new Guid("{B3EA7B65-4401-4663-BA9E-5A5E87CF9FAB}");

	internal static readonly Guid ALARM_STORAGE_TEMPLATE_NAMESPACE = new Guid("{3B5E9C6C-5718-453A-89B3-31BC7B689F66}");
}
