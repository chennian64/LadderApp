using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{54B1F615-F545-4600-8B00-D521FA39B1C0}")]
public class NWLEditorExportableOption : IExportableOption
{
	private static readonly string[] PATH = new string[1] { Options.NWL_SUB_KEY };

	public string Name => Strings.ExportableOption_NWLEditor;

	public IEnumerable<string> Path => PATH;

	public OptionRoot Root => (OptionRoot)4;
}
