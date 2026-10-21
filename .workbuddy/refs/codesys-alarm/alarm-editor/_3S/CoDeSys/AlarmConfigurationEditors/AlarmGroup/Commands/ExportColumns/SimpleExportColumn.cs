using System.Diagnostics;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.ExportColumns;

[DebuggerDisplay("{ColumnHeader}")]
internal sealed class SimpleExportColumn : IExportColumn
{
	private EExportColumns _eType;

	public EExportColumns ColumnType => _eType;

	public string ColumnHeader => _eType.ToString();

	public object Data => null;

	internal SimpleExportColumn(EExportColumns eType)
	{
		_eType = eType;
	}
}
