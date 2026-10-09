using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Windows.Forms;
using System.Xml;

namespace Inovance.InoPro.InoControls.Common;

public static class FileDialogHelper
{
	private static Dictionary<Guid, FileDialogState> s_states = new Dictionary<Guid, FileDialogState>();

	public static void LoadStatesFromStream(Stream stream)
	{
		if (stream == null)
		{
			throw new ArgumentNullException("stream");
		}
		try
		{
			XmlDocument xmlDocument = new XmlDocument();
			xmlDocument.Load(stream);
			s_states.Clear();
			foreach (XmlNode childNode in xmlDocument.DocumentElement.ChildNodes)
			{
				if (childNode is XmlElement && ((XmlElement)childNode).Name == "State")
				{
					try
					{
						Guid key = new Guid(((XmlElement)childNode)["GUID"].InnerXml);
						FileDialogState value = new FileDialogState
						{
							Directory = ((XmlElement)childNode)["Directory"].InnerXml,
							FilterIndex = int.Parse(((XmlElement)childNode)["FilterIndex"].InnerXml)
						};
						s_states[key] = value;
					}
					catch
					{
					}
				}
			}
		}
		catch
		{
		}
	}

	public static void RestoreState(FileDialog fd, Guid stateGuid)
	{
		if (fd == null)
		{
			throw new ArgumentNullException("fd");
		}
		s_states.TryGetValue(stateGuid, out var value);
		if (value != null)
		{
			try
			{
				fd.InitialDirectory = value.Directory;
			}
			catch
			{
			}
			try
			{
				fd.FilterIndex = value.FilterIndex;
			}
			catch
			{
			}
		}
	}

	public static void SaveStatesToStream(Stream stream)
	{
		if (stream == null)
		{
			throw new ArgumentNullException("stream");
		}
		using XmlTextWriter xmlTextWriter = new XmlTextWriter(stream, Encoding.Default);
		xmlTextWriter.Formatting = Formatting.Indented;
		xmlTextWriter.WriteStartDocument();
		xmlTextWriter.WriteStartElement("FileDialogHelper");
		foreach (KeyValuePair<Guid, FileDialogState> s_state in s_states)
		{
			xmlTextWriter.WriteStartElement("State");
			xmlTextWriter.WriteElementString("GUID", s_state.Key.ToString("B"));
			xmlTextWriter.WriteElementString("Directory", s_state.Value.Directory);
			xmlTextWriter.WriteElementString("FilterIndex", XmlConvert.ToString(s_state.Value.FilterIndex));
			xmlTextWriter.WriteEndElement();
		}
		xmlTextWriter.WriteEndElement();
		xmlTextWriter.WriteEndDocument();
	}

	public static void StoreState(FileDialog fd, Guid stateGuid)
	{
		if (fd == null)
		{
			throw new ArgumentNullException("fd");
		}
		FileDialogState fileDialogState = new FileDialogState();
		try
		{
			fileDialogState.Directory = Path.GetDirectoryName(fd.FileName);
		}
		catch
		{
			fileDialogState.Directory = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
		}
		fileDialogState.FilterIndex = fd.FilterIndex;
		s_states[stateGuid] = fileDialogState;
	}
}
