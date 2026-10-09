using System.Diagnostics;
using System.Diagnostics.CodeAnalysis;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.Versioning;
using _3S.CoDeSys.Core.Components;

[assembly: AssemblyTitle("SFC Implementation Object")]
[assembly: AssemblyDescription("Sequential Function Chart (SFC) implementation object")]
[assembly: AssemblyCompany("3S-Smart Software Solutions GmbH")]
[assembly: AssemblyProduct("CODESYS")]
[assembly: AssemblyCopyright("Copyright © 1994-2017 by 3S-Smart Software Solutions GmbH. All rights reserved.")]
[assembly: PlugInGuid("{42DD28C7-A216-41a9-97E5-B68A28CEA2EB}")]
[assembly: PlugInKey("RLFa8cnzSmnXHP2H6giBn/TI83xVRaLNlNBfQuBUo6QHyvsu49227FwTSlMAMjwS", "APFull")]
[assembly: SuppressIldasm]
[assembly: AssemblyVersion("3.5.11.10")]
[module: SuppressMessage("Automation Platform", "AP0004:AvoidOverridingCertainGenericObject2Methods", Scope = "member", Target = "_3S.CoDeSys.SFCObject.SFCProperty.#GetSerializableValue(System.String,_3S.CoDeSys.Core.Objects.IArchiveVersionInfo,_3S.CoDeSys.Core.Objects.IArchiveReporter)", Justification = "Overriding of GetSerializableValue() is required to fix unintentionally intoduced storage format incompatibility issue")]
