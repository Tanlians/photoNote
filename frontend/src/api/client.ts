import { clearToken, getToken } from './token'

interface Envelope<T> {
  code: number
  message: string
  data: T
  request_id: string
}

export class ApiError extends Error {
  readonly status: number
  readonly code: number
  readonly requestId: string

  constructor(message: string, status = 0, code = 0, requestId = '') {
    super(message)
    this.name = 'ApiError'
    this.status = status
    this.code = code
    this.requestId = requestId
  }
}

export function unwrapEnvelope<T>(payload: unknown): T {
  if (typeof payload !== 'object' || payload === null) {
    throw new ApiError('服务器返回了无法识别的响应')
  }
  const envelope = payload as Partial<Envelope<T>>
  if (typeof envelope.code !== 'number' || typeof envelope.message !== 'string') {
    throw new ApiError('服务器返回了无法识别的响应')
  }
  if (envelope.code !== 0) {
    throw new ApiError(envelope.message || '请求失败', 0, envelope.code, envelope.request_id || '')
  }
  return envelope.data as T
}

function notifyUnauthorized(): void {
  clearToken()
  if (typeof window !== 'undefined') {
    window.dispatchEvent(new CustomEvent('imagenote:unauthorized'))
  }
}

async function parseResponse<T>(response: Response): Promise<T> {
  const text = await response.text()
  let payload: unknown
  try {
    payload = text ? JSON.parse(text) : null
  } catch {
    throw new ApiError('服务器返回了非 JSON 响应', response.status)
  }

  let envelopeError: ApiError | null = null
  try {
    const data = unwrapEnvelope<T>(payload)
    if (!response.ok) {
      throw new ApiError('请求失败', response.status)
    }
    return data
  } catch (error) {
    if (error instanceof ApiError) {
      envelopeError = error
    } else {
      throw error
    }
  }

  if (response.status === 401) notifyUnauthorized()
  if (envelopeError) {
    envelopeError = new ApiError(
      envelopeError.message,
      response.status,
      envelopeError.code,
      envelopeError.requestId,
    )
  }
  throw envelopeError ?? new ApiError('请求失败', response.status)
}

export interface RequestOptions {
  method?: 'GET' | 'POST' | 'PUT' | 'PATCH' | 'DELETE'
  body?: unknown
  auth?: boolean
  headers?: Record<string, string>
}

export async function request<T>(path: string, options: RequestOptions = {}): Promise<T> {
  const headers: Record<string, string> = { Accept: 'application/json', ...options.headers }
  if (options.body !== undefined) headers['Content-Type'] = 'application/json'
  const token = getToken()
  if (options.auth !== false && token) headers.Authorization = `Bearer ${token}`

  const response = await fetch(`/api/v1${path}`, {
    method: options.method ?? 'GET',
    headers,
    body: options.body === undefined ? undefined : JSON.stringify(options.body),
  })
  return parseResponse<T>(response)
}

export async function upload<T>(
  path: string,
  form: FormData,
  onProgress?: (percent: number) => void,
): Promise<T> {
  return new Promise<T>((resolve, reject) => {
    const xhr = new XMLHttpRequest()
    xhr.open('POST', `/api/v1${path}`)
    xhr.setRequestHeader('Accept', 'application/json')
    const token = getToken()
    if (token) xhr.setRequestHeader('Authorization', `Bearer ${token}`)

    xhr.upload.onprogress = (event) => {
      if (event.lengthComputable && onProgress) {
        onProgress(Math.round((event.loaded / event.total) * 100))
      }
    }
    xhr.onerror = () => reject(new ApiError('网络连接失败，请稍后重试'))
    xhr.onload = () => {
      let payload: unknown
      try {
        payload = xhr.responseText ? JSON.parse(xhr.responseText) : null
      } catch {
        reject(new ApiError('服务器返回了非 JSON 响应', xhr.status))
        return
      }
      try {
        const data = unwrapEnvelope<T>(payload)
        if (xhr.status < 200 || xhr.status >= 300) {
          throw new ApiError('上传失败', xhr.status)
        }
        resolve(data)
      } catch (error) {
        if (xhr.status === 401) notifyUnauthorized()
        if (error instanceof ApiError) {
          reject(new ApiError(error.message, xhr.status, error.code, error.requestId))
        } else {
          reject(error)
        }
      }
    }
    xhr.send(form)
  })
}
