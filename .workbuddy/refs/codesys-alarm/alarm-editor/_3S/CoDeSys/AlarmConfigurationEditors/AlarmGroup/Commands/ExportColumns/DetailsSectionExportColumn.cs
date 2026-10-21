using System.Diagnostics;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.ExportColumns;

[DebuggerDisplay("{ColumnHeader}")]
internal sealed class DetailsSectionExportColumn : IExportColumn
{
	private int _iIndex;

	public EExportColumns ColumnType => EExportColumns.Details;

	public string ColumnHeader => ColumnType.ToString() + _iIndex;

	public object Data => _iIndex;

	internal DetailsSectionExportColumn(int iIndex)
	{
		_iIndex = iIndex;
	}
}
